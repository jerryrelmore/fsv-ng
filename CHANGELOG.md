## 0.8.5 — consolidated storage analysis

- Cancellable native duplicate scanner independent of rendering limits, exact byte verification, sortable file/directory groups, CSV/JSON exports and headless mode.
- Duplicate colors, visible-group links, isolation, redundant-byte heatmap and reveal/recenter controls across all layouts/themes.
- Persistent local hash cache keyed by file identity and metadata; no remote cache.
- Explicit single-file cleanup with revalidation; Linux kernel extent sharing where supported; remote SFTP reports remain read-only.
- Local, multi-root, hard-link, changed-file, cache and SFTP tests plus a duplicate-panel graphical smoke capture.

## 0.7.3 — centered zoom modifier

- Shift+wheel performs conventional centered zoom in Orbit/Fly without cursor recentering or rotation; cancels unfinished cursor panning.
- Both Shift keys work, Ctrl retains fine zoom, and walking speed and Shift movement boost are unchanged.
- Test centered zoom scaling, accumulation, reversibility and minimum distance.

## 0.7.2 — radial signage and snowflake topology

- One inward-reading, planar roof plaque per radial sector; fixed world-space orientation across all themes and a centered root plaque.
- Replace linear topology with radial root-centered network, real parent-child links, subtree angular allocation and adaptive ring spacing. Fit opens a near-overhead view; the minimap includes network links.
- Add geometry regression tests for plaque handedness and containment, and a six-branch network fixture.

## 0.7.1 — fixed-angle cursor zoom

- Replace rotating auto-focus with smoothly eased camera-plane panning and axial zoom. Scroll input never modifies yaw or pitch.
- Accumulate rapid scroll input against the pending camera position, preserve fine Ctrl+wheel control, and test fixed-angle zoom geometry.

## 0.7.0 — radial and topology views

- Native source checkout upgrades via `git pull --ff-only` and `./install.sh`; build and test before replacing the installed application.

- Add a faceted, size-weighted radial treemap and a separate root-to-leaf topology view.
- Four themes on all layouts, radial selection and collision, and sector minimap rendering.
- Cursor-targeted orbit/fly zoom and recentering, with fine Ctrl+wheel adjustment.
- Double-click reveals local files and directories in the OS file manager; explicit in-app navigation and previews remain.
- Add layout, focus and native explorer path regression tests and eight new visual smoke captures.

## 0.6.9 — movement speed and legend

- Double default keyboard movement and altitude speed; seven adjustable presets shared by Walk and Orbit/Fly.
- Add speed buttons and bracket shortcuts; retain Shift boost and wheel behavior for each mode.
- Restore hideable, color-mode-aware filesystem legend with K shortcut and theme-specific explanation.
- Test speed presets and adjustment bounds.

## 0.6.8 — Linux dock integration

- Use a stable initial GLFW window class (`fsv-ng`), then set the human-readable window title separately.
- Match the launcher with `StartupWMClass=fsv-ng` to keep the pinned and running GNOME dock icons grouped across versions.
- Validate the actual X11 window class in the Linux graphical smoke test.

## 0.6.7 — unified navigation and performance

- Merge Orbit and Fly into one camera; wheel translates along the view direction without a focus-distance limit, plus keyboard flight and fine Ctrl+wheel.
- Walk mode supports unlimited user-controlled altitude, collision-aware elevated travel and surface landing.
- Cache bloom and minimap; reduce bloom samples from 17 to five, discard unchanged snapshots, reuse metadata atlases, right-size atlas allocation and precompute TreeV links.
- Auto/High/Balanced/Fast render quality with adaptive scene resolution, reduced shadow sampling at lower settings, and FPS/resolution feedback.
- Add navigation and elevated-walking regression tests; preserve all four themes and signage.

## 0.6.6 — architectural signage

- Remove all screen-space floating file and directory labels, including selected-object labels.
- Extend real filesystem metadata plaques to Classic and Neon Grid; preserve Data City and Cyberpunk signage and theme-specific typography.
- Replace Labels with a Signs toggle that controls surface signage in every theme; selection and sidebar metadata remain unchanged.
- Require metadata atlas initialization in all four graphical smoke themes and capture signage-disabled variants.

## 0.6.5 — walking navigation repair

- Restore the small Python-era walking scale and climb the full native directory platform height.
- Destination-support-first collision, circular footprint, bounded substeps, wall sliding and safe roof landing.
- Wider MapV alleys and directory platform borders; reconcile walking position on scene rebuilds.
- Add automated walking, climbing, narrow alley, rooftop, refresh and actual MapV layout regression tests.

## 0.6.4 — meaningful neon architecture

- Remove decorative Cyberpunk windows; retain multicolor palette, illuminated outlines and ground light streaks.
- Correct roof UV handedness and orient roof metadata toward the camera quadrant; consistent outward wall coordinates.
- Rank immediate regular files and directories by scanned logical size with deterministic ties and display top three names and sizes on both metadata themes.
- Theme-specific floating typography and neon label styling; path-matched Cyberpunk accents.
- Add ranking and face-coordinate tests, plus eight additional visual smoke captures from different azimuths.

## 0.6.3 — Cyberpunk and readable Data City

- Fourth theme: Cyberpunk, with multicolored neon signs, illuminated windows, dark architectural surfaces and stylized wet pavement.
- Sharper Data City metadata: adaptive high-resolution tiles, larger and fewer facade panels, bright white lettering, restrained bloom and preserved panel aspect.
- Real scanned filesystem names on Cyberpunk signs; stable path-derived color accents.
- Theme preference supports all four modes; CI captures eight visualization combinations.

## 0.6.2 — visual themes

- Classic, Neon Grid and Data City materials, theme-aware UI palette, viewport-only glow and circuit-board floor patterns.
- Data City panels generated from actual filesystem metadata, including directory child names and file parent names.
- Theme toolbar control, T shortcut, command-line selection and saved user preference.
- CI captures both MapV and TreeV for each theme and checks the Data City atlas initializes.

## 0.6.1

- Add a blinking insertion caret to the focused location bar; restart the blink on editing and keep the caret visible at the end of long UTF-8 paths.

## 0.6.0 (native preview)

- Restore the original SVG icon and XDG desktop launcher integration.
- Native audio and optional libVLC 3 video previews; remote media confirmation and 64 MiB bounds.
- Linux/Windows change notifications and animated geometry; mesh and idle viewport caching.
- Confirmed local/SFTP single-file transfers, exclusive creation, same-device rename and non-recursive deletion.
- Two switchable location slots, persistent saved LAN profiles and transfer clipboard.
- Native watcher and exclusive file-operation regression tests, real loopback SFTP CI, desktop install checks and visual smoke screenshots.

## 0.5.3 (native corrective preview)

- Restore desktop TrueType typography, spacing, sorted columns, double-click navigation, smoother orbit, and view controls.
- Batched GPU mesh, directional lighting, cached PCF shadow map, fog, readable occlusion-aware labels and taller file blocks.
- Local/remote bounded PNG/JPEG/BMP previews and snapshot activity log.
- Linux graphical smoke test verifies font and shader initialization and uploads a screenshot.
- Embedded audio/video, animation of filesystem changes and event-driven monitoring remain pending.

## 0.5.2 (native preview)

- Shared C11 implementation using raylib and libssh2; no Python runtime.
- Native Linux and Windows x64 binary release pipeline; Linux smoke test and both-platform core tests.
- Native MapV/TreeV, size heights, movement, minimap, background scanning, SFTP browsing, polling, background local/remote text preview.
- Feature parity is incomplete; retain legacy source for reference.

## 0.5.1

- GPL-3.0-only licensing, upstream attribution and contribution/security documentation.
- Windows x64 source installer and launcher, optional local executable build.
- Windows-safe file preview handles, NTFS junction exclusion, cross-platform tests and Windows mouse-look.
- GitHub Actions tests on Linux and Windows and publishes platform-specific source packages with checksums.

## 0.5.0 (includes 0.4.0)

- Live local monitoring, remote polling, snapshot activity log and animated block changes.
- Read-only SFTP filesystem browsing with verified SSH keys.
- Local inspector thumbnails, bounded text/image previews, optional Qt audio/video playback and explicit bounded remote media download.
- Reuse GPU instance buffers where capacity allows; retain camera and selection on refresh.
- Added 13 regression tests; all 44 core tests and four shader compile/link checks pass. Full desktop and real SSH smoke tests remain outstanding.

# FSV-NG changelog

## 0.2.0
- Animated camera navigation and smooth zoom; direct mouse drag cancels motion.
- Clickable, draggable overview with selection and camera direction indicators.
- Cached directional soft-edged shadow mapping, configurable quality, grid, ambient and specular light, distance haze.
- Cached layout computations for TreeV.
- Expanded smoke test to both modes and shadow framebuffer; added five pure geometry tests and optional EGL shader compiler test.
- No new runtime dependencies or filesystem mutation features.

Validation: 15 unit tests, four shader compile/link checks on Mesa 4.5, Python and shell syntax. Full Qt desktop smoke test not run because PyQt6 and ModernGL are unavailable here.

## 0.3.0
- First-person walk/fly cameras and a restored orbital overview; camera modes in View menu and Explore toolbar action.
- WASD, mouse drag or optional X11/XWayland pointer-recentered mouse-look, crosshair selection and activation, altitude controls, configurable speed and temporary boost.
- Approximate terrain collision, short-step climbing, wall sliding and safe relocation from minimap; flight intentionally ignores block collisions.
- Focus loss stops movement and releases mouse-look; scene changes reset explorer position. Existing filesystem protections remain.
- Nine new navigation and collision tests; expanded optional graphical smoke test covers all three camera modes. No new dependencies.

## 0.3.1
- Both MapV and TreeV use consistent logarithmic file heights by default, including a visible minimum for empty files.
- Directory platforms vary by scanned descendant size on a shallower, walkable scale. Child boxes rest above their actual parent platform.
- View → Block height switches between size-based and uniform geometry. Legend reflects the selected mode.
- Added regression tests for size ordering, cross-mode consistency, nesting, extreme sizes and collision terrain.

Validation: 31 unit tests, all four GLSL shader pairs compiled/linked on Mesa OpenGL 4.5, Python and shell syntax. Full Qt desktop smoke test remains unrun here (PyQt6 and ModernGL unavailable).
