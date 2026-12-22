# Architecture

Status: Phase 1 code is written and compiles for the device (arm64 and arm64e) in a build copy; only partly tested on a device (Overlord-reported, not independently verified: install, some `ghostlifyctl` commands, Opera launch without Safe Mode; hook behaviour inside apps and sandboxed reads NOT tested). Present: the host-testable C core (`src/GLProfile.*`, `src/GLProvider.*`, `src/GLProcess.*`, `src/GLRouter.*`, `src/GLStore.*`), the ObjC store `src/GLStoreFile.{h,m}`, the `ghostlifyctl` tool (`tools/ghostlifyctl/`, D-012), `Tweak.xm`, `src/GLCraneProvider.{h,m}`, `Makefile`, `Makefile.host`, `control`, the libSandy profile (`layout/Library/libSandy/Ghostlify.plist`) and the root filter plist `Ghostlify.plist` (D-007). (Earlier revisions of this file said `Tweak.xm` and `src/GLCraneProvider.m` did not exist yet; that was true before T4, commit ebcd277, and is now historical.)

## Intended layout
- Objective-C + Theos/Logos tweak, rootless `/var/jb`, ElleKit, PreferenceLoader settings.
- `ProfileProvider` interface (pure C/ObjC, no Crane dependency) with two implementations: CraneProvider (libCrane via libSandy-granted XPC) and a test/fake provider. Missing Crane or libSandy => provider returns "none" => hooks pass through.
- `Profile` tuple validator: {marketing name, hw.machine (e.g. iPhone10,1), hw.model, ProductType, OS version, build} must be self-consistent before any hook returns a value.
- Intended hook surfaces (brief): MGCopyAnswer, uname, sysctlbyname, UIDevice, NSProcessInfo. As implemented in T4 (see "T4: hooks and routing" below): MGCopyAnswer keys ProductType/HWModelStr/ProductVersion; `uname` machine only; sysctlbyname `hw.machine`, `hw.model`, `kern.osproductversion`; ONLY `-[UIDevice systemVersion]` (model and name are NOT hooked, open item N6); `-[NSProcessInfo operatingSystemVersion]` and `isOperatingSystemAtLeastVersion:` (`operatingSystemVersionString` is NOT hooked, see Known leaks).
- libSandy profile plist at `layout/Library/libSandy/<Name>.plist` (Theos rootless prefixes /var/jb): `AllowedProcesses`, `Extensions` [{type: mach, extension_class: com.apple.app-sandbox.mach, mach_name: com.opa334.cranehelperd.xpc}, and since D-012 {type: file, extension_class: com.apple.app-sandbox.read, path: /var/jb/var/mobile/Library/Preferences/com.timigami.ghostlify.plist}].
- Multi-lane build layout and host tests: INSPIRATION from jjolano/shadow (BSD-3-Clause), no code copied.

## Toolchain (installed as user `claude`, outside repo; see docs/status.md for versions)
Theos + L1ghtmann iOS toolchain (clang 11.1.0) + theos/sdks (iPhoneOS15.6, 16.5). ldid (built from source) plus fakeroot and rsync (apt) are installed (C2 approved); versions and checks are in docs/status.md. On a device, the ad-hoc signed `ghostlifyctl` ran (Overlord-reported); tweak dylib signature acceptance inside apps is NOT tested.

## Test tracking: host vs on-device
| Area | Host-tested | On-device NOT tested |
|---|---|---|
| Profile validator, provider interface | T1/T2 ACCEPTED (64fe9c9): `make -f Makefile.host test`, counts in docs/status.md | n/a |
| Router and process gate (`src/GLRouter.*`, `src/GLProcess.*`) | T4 ACCEPTED (ebcd277): `make -f Makefile.host clean && make -f Makefile.host test`: test_router 2348 checks, test_process 22 checks, 0 failed; mutation checks RED then GREEN (docs/status.md "T4 evidence") | n/a |
| Profile validator, provider interface (re-run after T4) | test_profile 745, test_provider 85, test_consistency 1795, test_failclosed 24 checks, 0 failed | n/a |
| Plist store id validator and key builder (`src/GLStore.{h,c}`) | T8 ACCEPTED: `tests/test_store.c`, 936 checks, 0 failed (orchestrator-run); 3 worker-run mutation checks RED then GREEN (docs/status.md "T8 evidence") | n/a |
| Plist store reader/writer (`src/GLStoreFile.m`), `ghostlifyctl` (`tools/ghostlifyctl/main.m`), provider plist fallback | nothing (ObjC, device-only; current sources, including the P1.5-1 changes, built for arm64 and arm64e in a copy with -Werror on 2026-12-21: .deb 24908 bytes, SHA-256 e63dd676893b7f6b4bf5cdb9c28bed77968bf78791439b5db8f5811dd6392a91) | Run on device (Overlord-reported, earlier build without the P1.5-1 changes): `probe --app`, `probe --write-test` (PERSISTED, daemon read-back only), `set`, `get`, `list`, plist creation. NOT tested: plain `probe`, `clear`, plist read in a sandboxed app, libSandy file extension, provider plist fallback, on-disk Crane key persistence |
| Hooks (`Tweak.xm`: MGCopyAnswer, uname, sysctlbyname, UIDevice systemVersion, NSProcessInfo) | routing logic only (router/process host tests above); hook glue itself is compiled; no reported device evidence that it ran | all hook behaviour: needs iPhone 8 / Dopamine with a value-displaying app; MGCopyAnswer second-argument use by the real symbol and hookability (D-011, F1-F2), hook installation, spoofed values end to end |
| libSandy profile applies to target app | nothing | all |
| Crane XPC timing at app launch | nothing | all |
| arm64 vs arm64e | both slices built in a copy (`lipo -info` -> arm64 arm64e); linker warns about the arm64e ABI per object | arm64e: link ABI soundness, sign, run (not testable on iPhone 8). arm64: package installed and `ghostlifyctl` ran (Overlord-reported); tweak dylib behaviour inside apps NOT tested |
| `make package` | last run 2026-12-21 on the current sources in an rsync copy at /home/claude/work/p15final/src (orchestrator-run, `FINALPACKAGE=1`): passed with -Werror, arm64 and arm64e, .deb 24908 bytes, SHA-256 e63dd676893b7f6b4bf5cdb9c28bed77968bf78791439b5db8f5811dd6392a91; real `Tweak.xm` and `src/GLCraneProvider.m` exist. NOT run inside the repo checkout itself (root-owned; Theos runs as user `claude`). Contents of this .deb are not listed in docs/status.md; the T4 and T8 content listings there are from earlier, pre-P1.5-1 builds | An earlier 0.0.1 build was installed on the iPhone 8 (Overlord-reported); the 2026-12-21 build NOT installed; hook behaviour inside apps NOT tested |

## Pending confirmation
- Crane-Resources license / header sign-off (D-003): local-only `libCrane.h` approved (C1); vendoring into git still NOT approved
- DONE: libSandy rootless lookup path verified in code (read-only; see D-006). NOT verified on-device.
- DONE: ldid, fakeroot, rsync installed (see docs/status.md Toolchain table).
- Still UNVERIFIED after the partial device run: libsandy.tbd symbol completeness; `ellekit` and Crane package ids (D-006 open items).

## Packaging and local toolchain stubs (T3)
- Makefile: `THEOS_PACKAGE_SCHEME = rootless`, `ARCHS = arm64 arm64e`, `TARGET = iphone:clang:latest:15.0`, tweak `Ghostlify`, libraries `crane sandy`, flags `-fobjc-arc -Isrc -Wall -Werror`. `src/GLProviderFake.c` is host-test only and is not in the tweak sources.
- Staged layout under `/var/jb`: `Library/MobileSubstrate/DynamicLibraries/Ghostlify.{dylib,plist}` and `Library/libSandy/Ghostlify.plist` (profile: mach lookup of `com.opa334.cranehelperd.xpc`, see D-006, plus since D-012 a read extension for the single file `/var/jb/var/mobile/Library/Preferences/com.timigami.ghostlify.plist`) and `usr/bin/ghostlifyctl`.
- Local-only link stubs (NOT in git, must be re-created on every other machine): libSandy ships no .tbd and its dylib could not be built here (iOS SDK lacks xpc/xpc.h). The linker used here ignores TBD v5 JSON, so stubs must be TBD v4 YAML. Place copies at `$THEOS/lib/libsandy.tbd` and `$THEOS/lib/iphone/rootless/libsandy.tbd`. The Crane stub at `$THEOS/lib/iphone/rootless/libcrane.tbd` was converted from v5 to v4 for the same reason (original kept as `libcrane.v5.tbd.bak` beside it). `libCrane.h` stays local-only under `$THEOS/include` (D-003).
- Rootless targeting of both stubs: the libsandy.tbd below uses install-name `@rpath/libsandy.dylib`, and the libcrane.tbd is placed under `$THEOS/lib/iphone/rootless/`. The Theos rootless scheme sets rpath `/var/jb/usr/lib` (D-006, last table row), so the runtime location is resolved via rpath, not hard-coded. Checked: the install-name inside libcrane.tbd is `@rpath/libcrane.dylib` in both the v4 file and the v5 backup (libcrane.v5.tbd.bak). On a device: `ghostlifyctl` (links libcrane only) made libCrane calls (Overlord-reported), so libcrane resolved for the CLI (inferred). Not verified: either dylib loading inside an app.
- libsandy.tbd symbol completeness is still UNVERIFIED (no reported device evidence exercises it): the export list below (`_libSandy_applyProfile`, `_libSandy_works`) is hand-written, because the real dylib could not be built here.

libsandy.tbd (our own file):

    --- !tapi-tbd
    tbd-version: 4
    targets: [ arm64-ios, arm64e-ios ]
    install-name: '@rpath/libsandy.dylib'
    current-version: 0
    compatibility-version: 0
    exports:
      - targets: [ arm64-ios, arm64e-ios ]
        symbols: [ _libSandy_applyProfile, _libSandy_works ]
    ...

- arm64e: the build links, but ld warns "was built with an incompatible arm64e ABI compiler" for every arm64e object (cause not verified; probably the old arm64e ABI of clang 11.1.0). The arm64e slice is built, NOT tested; it may be unusable on iOS 16 arm64e devices (not the iPhone 8 target, which is arm64).

## T4: hooks and routing (host tests + compile only)
- `src/GLProcess.*` (pure C): injection gate, see D-010. `src/GLRouter.*` (pure C): routing of MGCopyAnswer keys `ProductType`, `HWModelStr`, `ProductVersion`; sysctlbyname names `hw.machine`, `hw.model`, `kern.osproductversion`; `isOperatingSystemAtLeastVersion:` comparison; uname machine copy. Host-tested by `tests/test_process.c` and `tests/test_router.c`.
- `src/GLCraneProvider.{h,m}` and `Tweak.xm`: device-only, compiled by Theos (arm64 and arm64e); installed on the iPhone 8 and Opera launched without Safe Mode (Overlord-reported), but no log lines or spoofed values were reported, so execution and behaviour are NOT verified. Hooks: MSHookFunction on `uname` (machine only), `sysctlbyname`, `MGCopyAnswer` (found via dlopen/dlsym of libMobileGestalt, skipped if the symbol is missing); Logos hooks on `-[UIDevice systemVersion]`, `-[NSProcessInfo operatingSystemVersion]`, `-[NSProcessInfo isOperatingSystemAtLeastVersion:]`.
- Process skip: SpringBoard, extensions, daemons and `com.apple.*` apps install no hook at all. Because `Ghostlify.plist` filters on `com.apple.UIKit` (D-007), the dylib is loaded into every UIKit process and the `%ctor` is the only gate.
- sysctlbyname on a too-small buffer returns -1 with errno ENOMEM and writes nothing (real sysctl copies a partial result); only read calls (no new value) are routed.
- Link dependency: `libsandy.dylib` and `libcrane.dylib` are linked via `@rpath` (rpath includes `/var/jb/usr/lib`); if either is missing the tweak dylib fails to load in that process, which is passthrough by construction. CydiaSubstrate is linked via `@rpath/CydiaSubstrate.framework/CydiaSubstrate` (provider on Dopamine unverified).

## Open items (T4 Checker, non-blocking, none fixed at T4; N1 since addressed)
- N1: addressed by T9 / D-011: the hook and the original take a second pointer-sized options argument and forward it (Tweak.xm:87-101). Whether the real symbol reads it is UNVERIFIED on iOS 16.7; NOT tested. (Earlier text said one argument; historical.)
- N2: if `libSandy_applyProfile` completes after the 500 ms timeout, the narrow mach extension may still be granted while the process stays passthrough (no hooks). NOT tested.
- N3: `sysctlbyname` with a too-small buffer returns -1 / ENOMEM without a partial copy (real sysctl copies a partial result). Deliberate; NOT compared on device.
- N6: only `-[UIDevice systemVersion]` is hooked; `-[UIDevice model]` and `name` return real values.

## Known leaks (Phase 1)
These are NOT spoofed. Spoofing them would need kernel and build strings that are not verified here and are not invented. They can contradict the spoofed model/OS:
- `uname` release/version fields, `kern.osrelease`, `kern.osversion`, `kern.version` (gap ACCEPTED for Phase 1, D-013; no Darwin or build strings are invented).
- `-[NSProcessInfo operatingSystemVersionString]` (still real).
- P1.5-2 backfill attempt: no verified source, nothing backfilled; see D-015 in docs/decisions.md (includes the verification procedure).
- Raw syscalls and `sysctl()` by MIB (only the name-based `sysctlbyname` is hooked).
- Screen bounds/scale and other hardware capabilities (a real iPhone 8 screen under a spoofed Pro model).
- CoreFoundation/system version plists (`SystemVersion.plist` and similar file reads).
- Other MGCopyAnswer keys (serial number, UDID, device class details, etc.) pass through.
- Internal frameworks that read the spoofed `isOperatingSystemAtLeastVersion:` / `systemVersion` inside the app process get the spoofed answer (can change framework behavior if spoofing a higher iOS than the real one).
- MGCopyAnswer hookability on iOS 16/17 (symbol shape, internal callers using `MGCopyAnswer_internal`) is UNVERIFIED on device.

## T8: Ghostlify plist store and `ghostlifyctl` (device-only; partly run on device, Overlord-reported, see docs/status.md Phase 1.5; sandboxed reads NOT tested)
- Why: Phase 1 had no writer for per-container profile data and Crane may not persist unknown container keys (D-009). D-012 adds a Ghostlify-owned plist and a debug CLI that also probes Crane key persistence.
- Files: `src/GLStore.{h,c}` (pure C key builder and id validator, host-tested), `src/GLStoreFile.{h,m}` (ObjC reader and atomic writer shared by tweak and CLI, device-only), `src/GLCraneProvider.m` (Crane keys first, then the plist, fail closed), `tools/ghostlifyctl/{Makefile,main.m}` (Theos TOOL, aggregate-linked from the root Makefile), `layout/Library/libSandy/Ghostlify.plist` (second Extension: read access to the single plist file).
- Data flow (tweak): active Crane container id -> Crane settings keys, else `<jbroot>/var/mobile/Library/Preferences/com.timigami.ghostlify.plist` entry `"<bundleId>|<containerId>"` -> `gl_profile_make` -> router. Any miss, parse error or validation failure => passthrough.
- Package contents (copy build): tweak dylib + filter plist, `/var/jb/Library/libSandy/Ghostlify.plist`, `/var/jb/usr/bin/ghostlifyctl` (arm64 + arm64e). `control` Depends stays `firmware (>= 15.0)` (D-008).
- Open (recorded in D-012): libSandy file extension on the `/var/jb` symlink path (NOT tested); which user should run the CLI (the CLI reached libCrane on device, run-as user not reported); on-disk Crane key persistence (`--write-test` reported PERSISTED, the daemon read-back only).
- T8 Checker N3-N10 (non-blocking, none fixed at T8; N3 and the safe part of N5 since resolved in code, D-014; details in docs/status.md "T8 Checker open items"): `open()` without `O_NONBLOCK`, unlocked read-modify-write, CLI `errno=0` print and SIGINT during `--write-test`, libSandy Success with the file token alone no longer proves the mach extension, container ids outside `[A-Za-z0-9._-]{1,128}` silently not spoofed, plist name equals the cfprefsd domain, no owner check on the reader, probe PERSISTED is not proof of on-disk persistence.
- Host test count: test_store 936 (covers only `gl_store_id_valid` and `gl_store_key`).
- Known leak gap accepted for Phase 1 (D-013): uname release/version, kern.osversion/osrelease, `operatingSystemVersionString`; backfill is Phase 1.5 (docs/plan.md).

## Store read guard (P1.5-1, D-014)
`src/GLSafeRead.{h,c}` is pure C and host-tested (`tests/test_saferead.c`). `GLStoreFile.m` `read_file()` calls `gl_safe_open_regular` (O_NOFOLLOW, O_CLOEXEC, O_NONBLOCK, regular-file and 64 KiB size check, then O_NONBLOCK cleared) so a FIFO or other non-regular file at the plist path cannot block the reader. Linked into the tweak and ghostlifyctl.
