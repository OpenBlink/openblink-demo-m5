# Security Policy

The development pins precede the upstream fix for CVE-2026-86547.
Only run trusted bytecode on this demo, and use it only with trusted peers.
RITE0400 validation is a format check, not a security boundary. Public
Registry releases remain on hold until the fixed upstream dependency is
available.

Keep the mruby/c pool allocator enabled: OpenBlink requires it to reclaim VM
allocations on reload.

## Reporting a Vulnerability

Please [report vulnerabilities privately on GitHub](https://github.com/OpenBlink/openblink-demo-m5/security/advisories/new).
Do not include vulnerability details in a public issue or pull request.
