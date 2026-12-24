# LX Device Kit implementation guide for coding agents

Scope is this directory and descendants. Commands start in the directory that contains `kit.py`. The kit must work as an independent tree. Use the same implementation path when this directory is embedded in a larger checkout.

## First read

1. Read [README.md](README.md), [SECURITY.md](SECURITY.md), [the porting guide](docs/PORTING.md) and [the complete wire contract](docs/PROTOCOL.md). For a breadboard, also read [START.md](docs/START.md). Treat the user-selected board revision and its official pinout as authoritative for hardware.
2. Parse [profile.json](protocol/profile.json), [lx.cddl](protocol/lx.cddl) and [cases.json](protocol/cases.json) before implementing messages. The profile lists UUIDs, direction, capability bits, limits, statuses, formats and sample digest. Fixtures use raw CBOR hex without lengths. A null reply means disconnect. Resolve a disagreement by reproducing it with a test and explaining it.
3. Start with `python3 kit.py check`. Record tool versions and any missing optional dependencies. Never require ESP-IDF to run the basic C11 and Python checks.

## Work from a small, verifiable target

- Unless specified otherwise, create a **new** directory with `python3 kit.py new out/my-board --name "My Board"`. Read `device.json` and `source.c` there. Adapt the file provider first. Use `python3 kit.py test-project out/my-board` after each change. This runs C code, so inspect third-party sources first.
- Reuse [lx_source](core/include/lx_device.h) for storage, [lx_secure](core/include/lx_secure.h) or a production TLS library for transport security, and [the reference radio](examples/esp32s3/main/radio.c) for ordering. For another language compare with [the Python port](reference/python/session.py). Avoid hard-coded model names, addresses, file titles, legacy services and product update paths.
- Explicitly name the exact board revision, flash size, BLE stack, owner approval method, indicator, power source and requested capabilities. Unknown pin mappings stay unresolved. Continue with computer-only work. Use the included pin map only for the documented reference board.
- Get file read working first. Grant no automatic capture, upload, delete, update, Wi-Fi or arbitrary file access. Verify full local approval of both certificate fingerprints. Never skip approval in a physical build. Use synthetic inputs only for fixtures. Keep keys, identities, recordings and measurements outside source and build artifacts.
- Building a binary does not authorize flashing, pairing, recording, revoking a grant, erasing a device, uploading content or making a repository public. Require a specifically authorized target for those actions. Follow [Apache-2.0](LICENSE) for the kit and check [third-party terms](THIRD_PARTY.md) for any dependencies you distribute.
- For changes to a generated project, also run `python3 kit.py interop --project out/my-board` when the TLS toolchain is available. This compares the name and content through a real host TLS session.
- For protocol changes, update profile, grammar, fixtures, C, Dart, Python, manual and negative tests together. For compatible device work keep wire 1 fixed. Do not relax the checks to accept a failing implementation.

## Deliver evidence

Run [TESTING.md](docs/TESTING.md) for touched layers. Include changed files, exact commands, target, capability mask, image digest if built, what passed, what failed and every missing real-device check. Separate host simulation, compilation, physical observations and release decisions. A virtual one-hour run, a fake adapter and a complete form do not certify hardware. Never fabricate field results.
