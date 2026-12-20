# Architecture

Status: design stub. No tweak code, Makefile, control or Tweak.xm exists yet.

## Intended layout
- Objective-C + Theos/Logos tweak, rootless `/var/jb`, ElleKit, PreferenceLoader settings.
- `ProfileProvider` interface (pure C/ObjC, no Crane dependency) with two implementations: CraneProvider (libCrane via libSandy-granted XPC) and a test/fake provider. Missing Crane or libSandy => provider returns "none" => hooks pass through.
- `Profile` tuple validator: {marketing name, hw.machine (e.g. iPhone10,1), hw.model, ProductType, OS version, build} must be self-consistent before any hook returns a value.
- Hook surfaces: MGCopyAnswer, uname, sysctlbyname (hw.machine, hw.model, kern.osversion, kern.osrelease etc.), -[UIDevice systemVersion/model], -[NSProcessInfo operatingSystemVersion(String)].
- libSandy profile plist at `layout/Library/libSandy/<Name>.plist` (Theos rootless prefixes /var/jb): `AllowedProcesses`, `Extensions` [{type: mach, extension_class: com.apple.app-sandbox.mach, mach_name: com.opa334.cranehelperd.xpc}].
- Multi-lane build layout and host tests: INSPIRATION from jjolano/shadow (BSD-3-Clause), no code copied.

## Toolchain (installed as user `claude`, outside repo; see docs/status.md for versions)
Theos + L1ghtmann iOS toolchain (clang 11.1.0) + theos/sdks (iPhoneOS15.6, 16.5). ldid, fakeroot, rsync NOT installed.

## Test tracking: host vs on-device
| Area | Host-tested | On-device NOT tested |
|---|---|---|
| Profile validator, provider interface | nothing yet | n/a |
| Hooks (5 APIs) | nothing yet | all: needs iPhone 8 / Dopamine |
| libSandy profile applies to target app | nothing | all |
| Crane XPC timing at app launch | nothing | all |
| arm64 vs arm64e | compile-only smoke of empty C file (both archs) | link, sign, run |

## Pending confirmation
- Crane-Resources license / header sign-off (D-003)
- libSandy rootless lookup path verified in code
- Installing ldid, fakeroot, rsync (see status)

## Packaging and local toolchain stubs (T3)
- Makefile: `THEOS_PACKAGE_SCHEME = rootless`, `ARCHS = arm64 arm64e`, `TARGET = iphone:clang:latest:15.0`, tweak `Ghostlify`, libraries `crane sandy`, flags `-fobjc-arc -Isrc -Wall -Werror`. `src/GLProviderFake.c` is host-test only and is not in the tweak sources.
- Staged layout under `/var/jb`: `Library/MobileSubstrate/DynamicLibraries/Ghostlify.{dylib,plist}` and `Library/libSandy/Ghostlify.plist` (profile: mach lookup of `com.opa334.cranehelperd.xpc`, see D-006).
- Local-only link stubs (NOT in git, must be re-created on every other machine): libSandy ships no .tbd and its dylib could not be built here (iOS SDK lacks xpc/xpc.h). The linker used here ignores TBD v5 JSON, so stubs must be TBD v4 YAML. Place copies at `$THEOS/lib/libsandy.tbd` and `$THEOS/lib/iphone/rootless/libsandy.tbd`. The Crane stub at `$THEOS/lib/iphone/rootless/libcrane.tbd` was converted from v5 to v4 for the same reason (original kept as `libcrane.v5.tbd.bak` beside it). `libCrane.h` stays local-only under `$THEOS/include` (D-003).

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
