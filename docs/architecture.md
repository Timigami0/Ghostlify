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
