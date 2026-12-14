# License and third-party dependencies

FSV-NG source is licensed under GPL-3.0-only; see LICENSE. The project is an independent reimplementation inspired by Daniel Richard G.'s fsv (https://sourceforge.net/projects/fsv/). No original fsv code or assets are knowingly included.

The source release does not bundle Python or dependency binaries. Ubuntu packages and Windows pip dependencies are installed from their respective upstream distribution services.

- PyQt6 and PyQt6-sip: Riverbank Computing, GPLv3 or commercial / SIP license as applicable. https://www.riverbankcomputing.com/software/pyqt/
- Qt: Qt contributors, LGPLv3/GPLv3 and other module-specific licenses. https://www.qt.io/licensing/open-source-lgpl-obligations
- NumPy: BSD-3-Clause. https://numpy.org/
- ModernGL and glcontext: MIT. https://github.com/moderngl/moderngl
- Paramiko: LGPL-2.1 (see installed distribution metadata for precise terms); cryptography and other transitive dependencies retain their licenses. https://www.paramiko.org/
- Python: Python Software Foundation License. https://www.python.org/

Consult installed distributions and upstream license texts for exact versions and transitive terms. The optional local PyInstaller build is intended for personal use. Redistributing a frozen bundle requires reviewing the actual included components, preserving notices, and providing applicable corresponding source and other license materials.
