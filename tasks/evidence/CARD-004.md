# CARD-004 evidence (commands run by the worker)

## Host tests (`make -B -f Makefile.host test`)
- `test_store`: 1878 checks, 0 failed, as root (three chmod 000 cases skipped with a NOTE).
- `runuser -u claude`: 1907 checks, 0 failed (includes chmod 000).
- AddressSanitizer + UBSan build: 1878 checks, 0 failed as root; 1907 checks, 0 failed as `claude`.
- The CoreFoundation used is the stand-in in `tests/CoreFoundation/` (unchanged), not Apple's code.
- First run of the new tests: 2 failed (`[symlink]`, `[no directory]`): the set path read `errno` in the same argument list as the call that sets it. Fixed in `src/GLCtlGlobal.h`.

## Mutation checks (throwaway copy)
sha256 before and after every restore: `src/GLStoreRoot.h` `dffaa9636b063a09e2ed07a862f35a4c2515c481d10c9f4e11089ca7cee5a4a2`; `src/GLCtlGlobal.h` `c6690fc97214fe9c33261764e5991c415fdd8d6ab74aa3186fa963028779af7e`. Each mutant: `test_store` exit 1; each restore: exit 0, 0 failed.

| Mutation | Failed checks | First failing check (`tests/test_store.c`) |
|---|---|---|
| a: global writer starts from a new root | 11 of 1878 | :359 set past the size limit; in the command tests :679 mode, entries, extras |
| b: tuple validation removed in set | 100 of 1878 | :601 [unknown machine] |
| c: invalid file treated as missing (writers) | 128 of 1878 | :252 [garbage bytes]; in the command tests :601 [garbage] |
| c2: invalid file treated as missing (get) | 24 of 1878 | :601 [garbage] |
| d: unreadable treated as missing (writers) | 20 of 1878 root, 36 of 1907 `claude` | :252 [symlink]; in the command tests :601 [symlink] |
| d2: unreadable treated as missing (get) | 8 of 1878 root, 12 of 1907 `claude` | :601 [symlink] |
| e: clear does not remove the key | 20 of 1878 | :602 [get after clear] |
| f: clear of an absent key writes | 2 of 1878 | :602 [clear, no key] |
| g: get ignores validation failure | 24 of 1878 | :601 [string globalProfile] |
| h: argument-count checks removed | 52 of 1878 | :601 [set] |
| i: shared load helper drops `globalProfile` | 30 of 1878 | :528 writers keep globalProfile; in the command tests :602 [get after other writers] |

## Device build (copy in `/home/claude/work/card004/src`, `make package FINALPACKAGE=1`)
- Exit 0. 23 "incompatible arm64e ABI compiler" lines; no other warning or error line.
- `.deb` 35198 bytes, sha256 `ca5140ca26b77bba06bce43eb84c1c4f47409b64cd0808029a76a68e0b2aaa44`.
- `dpkg-deb -c` lists Ghostlify.dylib, Ghostlify.plist, ghostlifyctl, libSandy/Ghostlify.plist, GhostlifyPrefs.bundle (binary, Info.plist, Root.plist) and the PreferenceLoader entry.
- `Ghostlify.dylib`: 238224 bytes, `lipo -info` arm64 arm64e, sha256 `7f6d9ad9ef082bffddc8b7b65295c022997082d5eaa1670d4a34e1f214c48605`.
- `ghostlifyctl`: 204096 bytes, `lipo -info` arm64 arm64e, sha256 `5628648905c0f77bd15b896eb62629e8fcc08b8d64e451bb3d1e366a1ba362b1`.
- `GhostlifyPrefs`: 171568 bytes, `lipo -info` arm64 arm64e, sha256 `f8b47c7e8a7eab348f0fcaf0e93a7017bed94333ea0fc3924740c1239b2f9e93`.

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
- Anything on a device: the `--global` commands, the footer text in Settings, the shared profile in an app.
- `tools/ghostlifyctl/main.m` (usage text, `--global` dispatch call, `@try` wrapper): compiled only. The dispatch predicate `gl_ctl_is_global` is host-tested.
- Apple's CoreFoundation behaviour (stand-in, XML subset).
- arm64e loading (ABI warning above).
- Concurrent writers (unlocked, unchanged).

## Verifier verdict
PASS (fresh read-only verifier, static review, no commands or device run), reject_count 0. Separately, the orchestrator re-ran mutations a (variant: 39 failed), b (100 failed) and e (20 failed), each RED then byte-identical GREEN, plus the non-root run (1907 checks, 0 failed) and the gate. Its first two tries at b only failed to compile (a warning under `-Werror`) and are not counted; the counted run used `-Wno-misleading-indentation`.
