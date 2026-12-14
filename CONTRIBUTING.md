# Contributing

Bug reports and pull requests are welcome. Include OS, FSV-NG version, GPU/driver, reproduction steps and a minimal test directory; redact credentials, paths and file contents.

Build the native C implementation with CMake and run `ctest --test-dir build --output-on-failure`. File operations must retain confirmation, no-overwrite behavior and non-recursive deletion. Keep strict SSH host verification. Test new operations only in disposable fixtures. Changes are contributed under GPL-3.0-only; only submit code you have the right to license.

For release changes update the native version, changelog, documentation and CI asset naming together.
