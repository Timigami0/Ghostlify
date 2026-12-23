# CARD-005 evidence (commands run by the worker)

## Host tests (`make -B -f Makefile.host test`)
- `test_store`: 3387 checks, 0 failed, as root (chmod 000 cases skipped with a NOTE).
- `runuser -u claude`: 3423 checks, 0 failed (includes chmod 000).
- AddressSanitizer + UBSan build of `test_store`: 3387 checks, 0 failed as root; 3423 checks, 0 failed as `claude`.
- The other test binaries: 0 failed.
- The CoreFoundation used is the stand-in in `tests/CoreFoundation/` (unchanged), not Apple's code.

## Mutation checks (throwaway copy)
sha256 before and after every restore: `src/GLSharedUI.h` `1d85b69908c8a3942fb0d183b78cbf371e366fa0a7aa5eb4473108e59ee4356e`; `src/GLStoreRoot.h` `9e3c788937da8ccb3d5a10918643728af87ee4ae95ca8863432a39bdf8458dbe`. Each mutant compiled and `test_store` exit 1; each restore: exit 0, 3387 checks, 0 failed.

| Mutation | Failed checks of 3387 | First failing line (`tests/test_store.c`) |
|---|---|---|
| 1 validation skipped on save | 9 | :965 |
| 2 range ignores the spoof limits | 14 | :896 |
| 3 range ignores the device row | 13 | :896 |
| 4 save drops other keys | 20 | :985 |
| 5 remove does nothing | 12 | :866 |
| 6 malformed stored value shown as valid | 8 | :866 |
| 7 over-long version truncated | 48 | :928 |
| 8 save write error reported as success | 6 | :1045 |
| 9 remove write error reported as success | 5 | :1046 |
| 10 remove of an absent key is an error | 2 | :964 |
| 11 embedded NUL accepted | 2 | :940 |
| 12 draft filled from an invalid value | 8 | :874 |
| 13 saved text ignores the mode | 1 | :973 |
| 14 format error reported as range error | 420 | :928 |
| 15 version text drops the patch | 9 | :866 |
| 16 tweak routing never loads the shared profile | 35 | :418 |

## Device build (copy in `/home/claude/work/card005/src`, `make package FINALPACKAGE=1`)
- Exit 0. 23 "arm64e ABI" lines; no other compiler warning or error line. Theos notice: no plutil, XML plists not optimized.
- `.deb` 38802 bytes, sha256 `04b1f5e46fa25eeca6d42019e7c4b05b4d59932cabf2921170157eb717a6a3aa`. This is the orchestrator's rebuild after removing the unverified `keyboard` = `numbers` setting from `Root.plist` (standard keyboard instead); the three binaries are unchanged from the worker's build.
- `dpkg-deb -c` lists Ghostlify.dylib, Ghostlify.plist, ghostlifyctl, libSandy/Ghostlify.plist, GhostlifyPrefs.bundle (binary, Info.plist, Root.plist) and the PreferenceLoader entry.
- `GhostlifyPrefs`: 204592 bytes, `lipo -info` arm64 arm64e, sha256 `3cd1873aaf6882e39383b7ba330ed36abc37bcce5cb0bcce6d7275082e0ed880`.
- `Ghostlify.dylib`: 238224 bytes, arm64 arm64e, sha256 `7f6d9ad9ef082bffddc8b7b65295c022997082d5eaa1670d4a34e1f214c48605`.
- `ghostlifyctl`: 204096 bytes, arm64 arm64e, sha256 `5628648905c0f77bd15b896eb62629e8fcc08b8d64e451bb3d1e366a1ba362b1`.
- Files outside `docs/` and `tasks/` in the copy compare equal to the repo.

## Gate
`./scripts/check.sh` exit 0:
```
PASS tracked-files
PASS host-tests (make exit 0)
PASS attribution
RESULT: PASS
```

## Checked
The items above. `prefs/Resources/Root.plist` parses with Python `plistlib`.

## NOT tested
- Anything on a device: the Settings section, the footer texts, the shared profile in an app.
- `prefs/GLPRootListController.m` and the wiring in `Root.plist`: compiled and parsed only.
- Preferences framework behaviour relied on: `valuesDataSource` / `titlesDataSource`, `PSListItemsController` calling the setter, `endEditing` committing the text field, the draft surviving the return from the list.
- Apple's CoreFoundation behaviour (stand-in, XML subset).
- arm64e loading (ABI warning above).
- Concurrent writers (unlocked, unchanged).

## Verifier verdict
PASS (fresh read-only verifier, static review, no commands or device run), reject_count 0. Separately, the orchestrator ran three mutations on `src/GLSharedUI.h`, all compiled, RED, then byte-identical GREEN: format and range rejection ignored on save (6 failed), remove error hidden (5), embedded NUL accepted (2); plus the non-root run (3423 checks, 0 failed) and the gate.
