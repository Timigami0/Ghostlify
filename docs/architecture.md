# Architecture

Status: partial. The host-testable C core (`src/GLProfile.*`, `src/GLProvider.*`), `Makefile`, `control`, the libSandy profile (`layout/Library/libSandy/Ghostlify.plist`) and the root filter plist `Ghostlify.plist` (D-007) exist. `Tweak.xm` and `src/GLCraneProvider.m` do NOT exist yet; they are T4 work.

## Intended layout
- Objective-C + Theos/Logos tweak, rootless `/var/jb`, ElleKit, PreferenceLoader settings.
- `ProfileProvider` interface (pure C/ObjC, no Crane dependency) with two implementations: CraneProvider (libCrane via libSandy-granted XPC) and a test/fake provider. Missing Crane or libSandy => provider returns "none" => hooks pass through.
- `Profile` tuple validator: {marketing name, hw.machine (e.g. iPhone10,1), hw.model, ProductType, OS version, build} must be self-consistent before any hook returns a value.
- Hook surfaces: MGCopyAnswer, uname, sysctlbyname (hw.machine, hw.model, kern.osversion, kern.osrelease etc.), -[UIDevice systemVersion/model], -[NSProcessInfo operatingSystemVersion(String)].
- libSandy profile plist at `layout/Library/libSandy/<Name>.plist` (Theos rootless prefixes /var/jb): `AllowedProcesses`, `Extensions` [{type: mach, extension_class: com.apple.app-sandbox.mach, mach_name: com.opa334.cranehelperd.xpc}].
- Multi-lane build layout and host tests: INSPIRATION from jjolano/shadow (BSD-3-Clause), no code copied.

## Toolchain (installed as user `claude`, outside repo; see docs/status.md for versions)
Theos + L1ghtmann iOS toolchain (clang 11.1.0) + theos/sdks (iPhoneOS15.6, 16.5). ldid (built from source) plus fakeroot and rsync (apt) are installed (C2 approved); versions and checks are in docs/status.md. Not tested: signing on a real device.

## Test tracking: host vs on-device
| Area | Host-tested | On-device NOT tested |
|---|---|---|
| Profile validator, provider interface | T1/T2 ACCEPTED (64fe9c9): `make -f Makefile.host test`, counts in docs/status.md | n/a |
| Hooks (5 APIs) | nothing yet | all: needs iPhone 8 / Dopamine |
| libSandy profile applies to target app | nothing | all |
| Crane XPC timing at app launch | nothing | all |
| arm64 vs arm64e | compile-only smoke of empty C file (both archs) | link, sign, run |
| In-repo `make package` | only in a temp copy with throwaway files (docs/status.md T3 evidence) | The repo build needs `Tweak.xm` and `src/GLCraneProvider.m` (T4) to exist; until then in-repo `make package` is expected to fail. Install and run on device NOT tested |

## Pending confirmation
- Crane-Resources license / header sign-off (D-003)
- DONE: libSandy rootless lookup path verified in code (read-only; see D-006). NOT verified on-device.
- DONE: ldid, fakeroot, rsync installed (see docs/status.md Toolchain table).
- UNVERIFIED until device testing: libsandy.tbd symbol completeness; `ellekit` and Crane package ids (D-006 open items).

## Packaging and local toolchain stubs (T3)
- Makefile: `THEOS_PACKAGE_SCHEME = rootless`, `ARCHS = arm64 arm64e`, `TARGET = iphone:clang:latest:15.0`, tweak `Ghostlify`, libraries `crane sandy`, flags `-fobjc-arc -Isrc -Wall -Werror`. `src/GLProviderFake.c` is host-test only and is not in the tweak sources.
- Staged layout under `/var/jb`: `Library/MobileSubstrate/DynamicLibraries/Ghostlify.{dylib,plist}` and `Library/libSandy/Ghostlify.plist` (profile: mach lookup of `com.opa334.cranehelperd.xpc`, see D-006).
- Local-only link stubs (NOT in git, must be re-created on every other machine): libSandy ships no .tbd and its dylib could not be built here (iOS SDK lacks xpc/xpc.h). The linker used here ignores TBD v5 JSON, so stubs must be TBD v4 YAML. Place copies at `$THEOS/lib/libsandy.tbd` and `$THEOS/lib/iphone/rootless/libsandy.tbd`. The Crane stub at `$THEOS/lib/iphone/rootless/libcrane.tbd` was converted from v5 to v4 for the same reason (original kept as `libcrane.v5.tbd.bak` beside it). `libCrane.h` stays local-only under `$THEOS/include` (D-003).
- Rootless targeting of both stubs: the libsandy.tbd below uses install-name `@rpath/libsandy.dylib`, and the libcrane.tbd is placed under `$THEOS/lib/iphone/rootless/`. The Theos rootless scheme sets rpath `/var/jb/usr/lib` (D-006, last table row), so the runtime location is resolved via rpath, not hard-coded. Checked: the install-name inside libcrane.tbd is `@rpath/libcrane.dylib` in both the v4 file and the v5 backup (libcrane.v5.tbd.bak). Not verified: neither dylib was loaded on a device.
- libsandy.tbd symbol completeness is UNVERIFIED until device testing: the export list below (`_libSandy_applyProfile`, `_libSandy_works`) is hand-written, because the real dylib could not be built here.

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
- `src/GLCraneProvider.{h,m}` and `Tweak.xm`: device-only, compiled by Theos (arm64 and arm64e), NOT run anywhere. Hooks: MSHookFunction on `uname` (machine only), `sysctlbyname`, `MGCopyAnswer` (found via dlopen/dlsym of libMobileGestalt, skipped if the symbol is missing); Logos hooks on `-[UIDevice systemVersion]`, `-[NSProcessInfo operatingSystemVersion]`, `-[NSProcessInfo isOperatingSystemAtLeastVersion:]`.
- Process skip: SpringBoard, extensions, daemons and `com.apple.*` apps install no hook at all. Because `Ghostlify.plist` filters on `com.apple.UIKit` (D-007), the dylib is loaded into every UIKit process and the `%ctor` is the only gate.
- sysctlbyname on a too-small buffer returns -1 with errno ENOMEM and writes nothing (real sysctl copies a partial result); only read calls (no new value) are routed.
- Link dependency: `libsandy.dylib` and `libcrane.dylib` are linked via `@rpath` (rpath includes `/var/jb/usr/lib`); if either is missing the tweak dylib fails to load in that process, which is passthrough by construction. CydiaSubstrate is linked via `@rpath/CydiaSubstrate.framework/CydiaSubstrate` (provider on Dopamine unverified).

## Known leaks (Phase 1)
These are NOT spoofed. Spoofing them would need kernel and build strings that are not verified here and are not invented. They can contradict the spoofed model/OS:
- `uname` release/version fields, `kern.osrelease`, `kern.osversion`, `kern.version`.
- `-[NSProcessInfo operatingSystemVersionString]` (still real).
- Raw syscalls and `sysctl()` by MIB (only the name-based `sysctlbyname` is hooked).
- Screen bounds/scale and other hardware capabilities (a real iPhone 8 screen under a spoofed Pro model).
- CoreFoundation/system version plists (`SystemVersion.plist` and similar file reads).
- Other MGCopyAnswer keys (serial number, UDID, device class details, etc.) pass through.
- Internal frameworks that read the spoofed `isOperatingSystemAtLeastVersion:` / `systemVersion` inside the app process get the spoofed answer (can change framework behavior if spoofing a higher iOS than the real one).
- MGCopyAnswer hookability on iOS 16/17 (symbol shape, internal callers using `MGCopyAnswer_internal`) is UNVERIFIED on device.
