# Feature map

| Path | What it holds |
|---|---|
| `Tweak.xm` | Logos entry point: resolves the profile once, then installs the hooks |
| `Ghostlify.plist` | Injection filter (bundle `com.apple.UIKit`) |
| `src/GLProfile.c/.h` | Device table, version parser, profile validator |
| `src/GLProvider.c/.h`, `src/GLProviderFake.c` | Provider interface, fail-closed resolve, fake for host tests |
| `src/GLCraneProvider.h/.m` | Crane-backed provider via libSandy (device only) |
| `src/GLProcess.c/.h` | Process injection gate |
| `src/GLRouter.c/.h` | Answers for MGCopyAnswer keys, sysctl names, uname, OS version |
| `src/GLStore.c/.h`, `src/GLStoreFile.h/.m` | Ghostlify plist: entry keys (C), file read and write (Foundation) |
| `src/GLSafeRead.c/.h` | Guarded open and fstat for the store file |
| `tools/ghostlifyctl/` | Debug CLI (probe, set, get, clear, list) |
| `tests/`, `Makefile.host` | Host tests: `make -f Makefile.host test` |
| `Makefile`, `control` | Theos rootless build and package metadata |
| `layout/` | Packaged files: libSandy profile |
| `docs/ui-spec.md` | Phase 2 UI spec (spec only, nothing implemented) |
| `scripts/check.sh` | Gate: forbidden tracked files, host tests, attribution trailers |
| `tasks/` | `BACKLOG.md`, `IN_PROGRESS/`, `evidence/` |
