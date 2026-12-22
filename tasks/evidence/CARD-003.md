# CARD-003 evidence (commands run by the worker)

## Host tests (`make -B -f Makefile.host test`)
- `test_store`: 1405 checks, 0 failed, as root (both chmod 000 cases skipped with a NOTE).
- `runuser -u claude`: 1420 checks, 0 failed (includes chmod 000).
- AddressSanitizer + UBSan build of `test_store`: 1405 checks, 0 failed as root; 1420 checks, 0 failed as `claude`.
- Routing tests run `src/GLStoreRoot.h` on `tests/CoreFoundation/CoreFoundation.h`, a stand-in, not Apple's code.

## Mutation checks on `src/GLStoreRoot.h` (throwaway copy)
sha256 before and after every restore: `4e45b40b65c49464b8d434a1bc6504ed233e5655dfa99eba38f82ced23646b0a`. Each mutant: make exit 2; each restore: make exit 0.

| Mutation | Failed checks (of 1405) | First failing check (`tests/test_store.c`) |
|---|---|---|
| a: mode ignored, shared always used | 24 | :415 profile compare, label "" (no uiMode) |
| b: mode ignored, own always used | 32 | :415 [global shared, chosen] |
| c: `own != OK` guard removed | 40 | :415 [global shared, NONE] |
| d: malformed shared falls back to own | 29 | :414 [not a dict] |
| e: missing shared returns ERROR | 2 | :414 [global, no shared] |
| f: unusable file returns ERROR | 24 | :414 [missing] |
| g: shared validation result ignored | 4 | :414 [unknown machine] |
| h: `*p` not zeroed on ERROR | 14 | :415 [not a dict] |

## Makefile.host header tracking (plain `make`, throwaway copy)
Compile lines in `make -n -f Makefile.host test` after a full build:

| Step | New | `HEAD` version |
|---|---|---|
| nothing touched | 0 | 0 |
| touch `src/GLStoreRoot.h` | 8 | 0 |
| touch `src/GLStoreFile.h` | 8 | 0 |
| touch `src/GLStore.h` | 8 | 8 |
| touch `tests/CoreFoundation/CoreFoundation.h` | 8 | 0 |
| touch `tests/check.h` | 8 | 8 |
| `#error` added to `GLStoreRoot.h`, `make test` exit | 2 | 0 |

## Device build (copy in `/home/claude/work/card003/src`, `make package FINALPACKAGE=1`)
- Exit 0. 23 "incompatible arm64e ABI compiler" lines; no other warning or error line.
- `.deb` 33602 bytes, sha256 `bde8e1c64db615988da3851302b767d6f227d48090dac0e2019d7bd4423b60e8`.
- `dpkg-deb -c` lists Ghostlify.dylib, Ghostlify.plist, ghostlifyctl, libSandy/Ghostlify.plist, GhostlifyPrefs.bundle and the PreferenceLoader entry.
- `Ghostlify.dylib`: 238224 bytes, `lipo -info` arm64 arm64e, sha256 `bf508ba6dbc925d28b92af8c0464d5d9d015945de54f236df62758c16d602aaf`.
- `ghostlifyctl`: 204032 bytes, `lipo -info` arm64 arm64e, sha256 `0bb35e663089be4e96c4bf21cd11f0a46adc1b1cde9307869278f1c5ea518780`.
- `GhostlifyPrefs`: 171568 bytes, `lipo -info` arm64 arm64e, sha256 `1459edccb462ee041ad5bfbad2da20f8a9cbde7c2822de8ada8e4dcb4413ae09`.

## Gate
`./scripts/check.sh` exit 0:
```
PASS tracked-files
PASS host-tests (make exit 0)
PASS attribution
RESULT: PASS
```

## Checked
The items above.

## NOT tested
- Anything on a device: mode routing, shared profile in an app, `shared_invalid` log, resolve time against the 500 ms bound.
- `src/GLStoreFile.m` (`GLStoreApplyUIMode`) and `src/GLCraneProvider.m`: compiled only, no test.
- Apple's CoreFoundation behaviour (stand-in, XML subset; binary plists and non-UTF-8 strings not exercised).
- arm64e loading (ABI warning above).
- Concurrent writers (unlocked, unchanged).

## Verifier verdict
PASS (fresh read-only verifier, static review, no commands or device run), reject_count 0. Separately, the orchestrator re-ran mutation c, a variant of d (malformed shared profile returns OK), the header rebuild check and the gate: same outcome.
