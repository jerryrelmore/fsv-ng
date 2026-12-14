# Security

Use a normal non-admin account and trusted SSH servers. No password storage, remote shell execution, automatic host-key acceptance or privileged runtime is required.

Version 0.6.0 adds user-confirmed write operations. Use a restricted SSH account and backups; permanent deletion has no undo. Existing destinations are not overwritten by the application, regular-file copies use exclusive creation, and deletion is non-recursive. Partial transfers may remain. The application is not a sandbox and is not designed to defend against adversarial directory replacement or malicious servers. Do not preview untrusted media without considering decoder risks; optional VLC is supplied by the user.

Report vulnerabilities privately via GitHub private vulnerability reporting if enabled, or contact the maintainer privately through GitHub. Never post credentials, private paths, file contents or host keys in issues.
