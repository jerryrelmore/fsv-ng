# Native FSV-NG 0.6.0 notices

FSV-NG is GPL-3.0-only. Corresponding application source and build scripts are in the v0.6.0 tag and source archive at https://github.com/jerryrelmore/fsv-ng. The original fsv by Daniel Richard G. inspired this independent implementation.

The C build uses raylib 5.5 (zlib/libpng license; includes GLFW and other bundled permissively licensed components) from https://github.com/raysan5/raylib/tree/5.5, and libssh2 (BSD-3-Clause) from https://github.com/libssh2/libssh2. Linux links the system libssh2; Windows statically links the vcpkg libssh2/OpenSSL/zlib dependency set. The Windows build includes dependency copyright files from vcpkg. OpenSSL 3 uses Apache-2.0; zlib uses the zlib license. See included notices and upstream sources for exact terms. The CI logs identify the vcpkg revision and resolved package versions. All FSV-NG modifications are provided in the corresponding source archive; raylib source is fetched unchanged at the specified tag.

The native shadow map follows the raylib 5.5 shadowmap example by TheManTheMythTheGameDev (zlib/libpng license); the preview uses the stb_image header distributed with raylib (MIT/public-domain dual license). System fonts are loaded from the user's OS and are not redistributed.

Optional video playback loads the user's installed libVLC 3.x (LGPL-2.1-or-later) at runtime, using its public C API; no VideoLAN software is included in release packages. Native audio uses raylib's included audio decoders; their notices are shipped with the release.
