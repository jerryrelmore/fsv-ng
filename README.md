# FSV-NG 0.5.3 — native preview

An independent GPL-3.0-only 3D filesystem explorer inspired by Daniel Richard G.'s fsv. This is the corrective release of the shared C11 implementation for Windows and Linux, using raylib/OpenGL and libssh2. No Python, Python virtual environment, or PyInstaller is required to run the native application.

## Install

Visit [GitHub Releases](https://github.com/jerryrelmore/fsv-ng/releases). The native release is a prerelease until platform and feature parity testing is complete.

**Windows 10/11 x64:** extract the Windows native ZIP and double-click `fsv-ng.exe`. Keep the notices beside it. It is unsigned; verify its SHA-256 checksum and the repository provenance. No Python or administrator access required. Uninstall by deleting the extracted directory.

**Ubuntu 26.04 x64:** extract the Linux native tarball, run `./fsv-ng` or `./install-native.sh` to install in your user account. Run `./uninstall-native.sh` from the extracted directory to remove it. The native binary needs a compatible OpenGL driver, X11/XWayland and system libssh2. If dependencies are missing: `sudo apt install libssh2-1t64 libgl1 libx11-6 libxrandr2 libxi6 libxcursor1 libxinerama1 libasound2t64`. No compiler or Python needed for a binary install. Ubuntu 24.04 CI is the build baseline; Ubuntu 26.04 hardware compatibility is not yet verified.

## Native controls

Type a local directory or `sftp://username@192.168.1.50/data` into the location field and press Enter or Go. SSH key authentication and an already verified host in your user's OpenSSH known_hosts are required. No password prompts, remote writes or shell execution. Remote scanning may be slow; start with a small directory. SSH paths are literal, not percent-decoded.

MapV/TreeV, size-dependent heights, directory tree navigation, selection, bounded scanning, polling every 30 seconds (toggle Live), background text and image previews for local and remote regular files, local default-app opening with confirmation, and first-person movement are available. Click a block or directory row, then Enter directory or Text preview. V cycles Orbit/Walk/Fly; F fits; L toggles mouse-look; WASD moves; Space/Q fly vertically; E targets a block. Drag to orbit, right-drag to pan or look, wheel zooms or changes speed. Minimap click relocates the view. Directory totals are logical bytes and may be partial. The renderer caps visible blocks at 1,800 and scan entries at 50,000 by default; the Limit toolbar button or `--limit 100000` can raise the cap to 250,000. Linux uses an installed Ubuntu, DejaVu or Liberation TrueType font; Windows uses Segoe UI or Arial. The 3D view occupies its own viewport, so the sidebar does not obscure the framed scene.

This preview is not yet a feature-complete replacement for the 0.5.1 Python edition: embedded audio/video, animated geometry changes and native event monitoring remain to be ported. Rendering now uses a single GPU-batched mesh rather than one draw per block; directional lighting, cached shadow maps, haze, system fonts, collision-aware labels, sorting, image previews and an activity panel are restored. PNG, JPEG and BMP previews are limited to 16 MiB and 24 megapixels, including remote images. The activity panel reports snapshot changes; incomplete scans suppress unconfirmed additions/deletions. Live refresh is snapshot polling rather than per-file events. The old source remains in the repository for reference, but it is not required by native binaries.

## Build from source (Linux)

```bash
sudo apt install build-essential cmake git pkg-config libssh2-1-dev libgl1-mesa-dev libasound2-dev libx11-dev libxrandr-dev libxi-dev libxcursor-dev libxinerama-dev
cmake -S native -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/fsv-ng
```

Windows build: use Visual Studio 2022 C++ tools, CMake and vcpkg, install `libssh2[openssl]:x64-windows-static`, configure with the vcpkg CMake toolchain and `-DVCPKG_TARGET_TRIPLET=x64-windows-static`, then build Release. See CI for exact commands. The C implementation does not depend on Python.

See [LICENSE](LICENSE), [NATIVE-THIRD-PARTY.md](NATIVE-THIRD-PARTY.md), [CONTRIBUTING.md](CONTRIBUTING.md), and [SECURITY.md](SECURITY.md).

The previous Python documentation is in [LEGACY-README.md](LEGACY-README.md).
