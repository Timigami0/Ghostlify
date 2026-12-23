# CARD-002 evidence (commands run by the worker; mutation h by the orchestrator)

## Host tests (`make -B -f Makefile.host test`)
- `test_store`: 1145 checks, 0 failed, as root (chmod 000 writer case skipped with a NOTE).
- Same test binary via `runuser -u claude`: 1152 checks, 0 failed (includes chmod 000).
- AddressSanitizer + UBSan build of `test_store`: 1145 checks, 0 failed, exit 0.
- Store tests run `src/GLStoreRoot.h` on `tests/CoreFoundation/CoreFoundation.h`, a stand-in, not Apple's code.
- Scratch cross-check: `python3 -I` plistlib read a file written by the core; the core read and rewrote an XML plist written by plistlib, and plistlib read the result (uiMode and extra keys kept).

## Mutation checks on `src/GLStoreRoot.h`
sha256 before and after every restore: `922755e5cada9aa6fea1b293e48e587af88fe4a0b7f35d455c954184763119d0`. Each mutant: make exit 2; each restore: make exit 0.

| Mutation | Failed checks (of 1145) | First failing check in `tests/test_store.c` |
|---|---|---|
| a: entry write rebuilds root from version+entries | 15 | :209 `stored_mode(p, mode) && entry_is(...)` [global] |
| b: mode write drops entries | 6 | :197 entries `CFEqual` before/after |
| c: invalid file treated as missing, entry writer | 67 | :251 [garbage bytes] `set_entry(...) == want` |
| d: same, mode writer | 40 | :253 [garbage bytes] `gl_root_write_mode(...) == want` |
| e: unreadable treated as missing | 6 | :251 [symlink] `set_entry(...) == want` |
| f: version check removed | 25 | :251 [version missing] `set_entry(...) == want` |
| g: unknown mode value reads as global | 6 | :170 [unknown value] `g == cases[i].global` |
| h: float check on version removed | 5 | :251 [version real 1.0] `set_entry(...) == want` |

## Device build (copy in `/home/claude/work/card002/src`, `make package FINALPACKAGE=1`)
- Exit 0. 23 `ld: warning` lines, all the known "incompatible arm64e ABI compiler" warning; no other warning.
- `.deb` 32660 bytes, sha256 `c739efbfadb2120acc3bff4d1175d889fe2ff618d644c431a6128288a8606019`.
- `dpkg-deb -c` lists Ghostlify.dylib, ghostlifyctl, libSandy/Ghostlify.plist, GhostlifyPrefs.bundle and the PreferenceLoader entry.
- `Ghostlify.dylib`: 238160 bytes, `lipo -info` arm64 arm64e, sha256 `7f79b4ee98d2623fb19de997f4698f7b7e3008979dc632ec3126c4f5ec458452`.
- `ghostlifyctl`: 203840 bytes, `lipo -info` arm64 arm64e, sha256 `5d806873e61020fd824ef87d2df0d8a62f5851a2ba9ea0c9b0c2ba5ac45d65f9`.
- `GhostlifyPrefs`: 171376 bytes, `lipo -info` arm64 arm64e, sha256 `16d9c8b7d7f88146caf2c21e870d6c08b57ee140f846e02bb91929abe8331a48`.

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
- Anything on a device: Settings controller, ghostlifyctl, tweak lookup, libSandy access.
- Apple's CoreFoundation behaviour (the stand-in covers an XML subset; binary plists not exercised).
- `src/GLStoreFile.m` and `prefs/GLUIModeStore.m` wrappers: compiled only, no test.
- arm64e loading (ABI warning above).
- Concurrent writers (unlocked, unchanged).

## Verifier verdict
PASS (fresh read-only verifier, static review, no commands or device run), reject_count 0. Its note that the stand-in's `CFNumberGetValue` hid the float check was then fixed in `tests/CoreFoundation/CoreFoundation.h` and covered by mutation h.
