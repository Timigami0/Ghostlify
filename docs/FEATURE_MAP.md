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
| `src/GLStoreRoot.h` | Private C core of the store: load, atomic save, writers, UI mode routing |
| `src/GLSafeRead.c/.h` | Guarded open and fstat for the store file |
| `src/GLCtlGlobal.h` | `ghostlifyctl set/get/clear --global` logic (plain C, host-tested) |
| `src/GLSharedUI.h` | Decisions of the Settings "Shared profile" section (plain C, host-tested) |
| `prefs/` | PreferenceLoader bundle: Local/Global mode and shared profile |
| `tools/ghostlifyctl/` | Debug CLI (probe, set, get, clear, list; `--global` set, get, clear) |
| `tests/`, `Makefile.host` | Host tests: `make -f Makefile.host test` |
| `tests/CoreFoundation/` | Test stand-in for the CoreFoundation calls the store uses (not Apple's code) |
| `Makefile`, `control` | Theos rootless build and package metadata |
| `layout/` | Packaged files: libSandy profile |
| `docs/ui-spec.md` | Phase 2 UI spec (partly built: section 6) |
| `scripts/check.sh` | Gate: forbidden tracked files, host tests, attribution trailers |
| `tasks/` | `BACKLOG.md`, `IN_PROGRESS/`, `evidence/` |
