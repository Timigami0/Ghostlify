# Status

## DAY RUN snapshot (updated at stop)
1. T1 ACCEPTED (reject_count 0): `make -f Makefile.host test` -> 745/85/1795/24 checks, 0 failed (4 binaries); mutation checks RED->GREEN.
2. T2 ACCEPTED (reject_count 0): same command; 3 mutation checks (memchr guard, validate call, zeroing) went RED and restored byte-identical.
3. T3 BLOCKED (retry rejected by fresh Checker; 4 docs contradictions open: status.md:24 libCrane.h line, architecture.md:19 host-tested row, requirements.md:26, plan.md:14 + plan.md:7 GLProfileTable.c; plus control Depends vs Decision 4). Root Ghostlify.plist created (D-007). Awaiting Overlord.
4. T4, T5, T6 NOT STARTED: T4 depends on T3 and must skip SpringBoard, extensions and non-app daemons at init (D-007).
5. Nothing tested on-device; arm64e built (temp copy) but NOT tested; ld warns about arm64e ABI (clang 11.1.0).

Phase: DAY RUN. Commits on claude/brave-ride-svw146 (see git log); host-testable C core exists; Tweak.xm / src/GLCraneProvider.m (T4) not yet written.

## Identity
Login Timigami0 (via `gh api user`); origin Timigami0/Ghostlify; branch claude/brave-ride-svw146. `gh auth status` still reports GH_TOKEN invalid (token is proxy-injected; API calls work). README.md and LICENSE untouched.

## Toolchain (installed as non-root user `claude`, under /home/claude; $THEOS=/home/claude/theos)
| Item | Version / rev | Checked | NOT tested |
|---|---|---|---|
| Theos | bdd2cd1d2fb7b749d43e4bd97df2e36fa2343bdd (shallow clone + submodules); install-theos NOT run (it calls sudo apt); steps done manually after reading it | clone OK | `make`, `make package` |
| theos/sdks | 0222fd5413cf4b9af096f37b4621afa2688572f7; only iPhoneOS15.6 and 16.5 SDKs copied | dirs present | linking against them |
| iOS toolchain | L1ghtmann/llvm-project release "latest" x86_64, clang 11.1.0; tarball sha256 a72a7a577e2fbe2838b6b5e9c72034fa7d114af96f0e1d4b016f18730ce4056e | `clang -target arm64-apple-ios15.0 -c` and `arm64e` on an empty C file: both produced Mach-O objects | linking, ObjC/Logos compile, arm64e ABI, signing |
| ldid (Procursus) | built from v2.1.5-procursus8 as user `claude` -> $THEOS/bin/ldid (needed `apt install libplist-dev`, approved under C2) | `ldid` prints "Link Identity Editor v2.1.5-procursus8"; used by `make package` signing step | signing on a real device |
| fakeroot, rsync, libplist-dev, libtool | installed via apt (C2 approved) | `command -v fakeroot rsync` -> /usr/bin/fakeroot, /usr/bin/rsync | n/a |
| libSandy | header in $THEOS/include (rev 9c77311, 1.1.6-4); real dylib NOT buildable (iOS SDK lacks xpc/xpc.h); local TBD v4 stub libsandy.tbd instead (see architecture.md) | stub links in temp build | real libsandy behaviour, stub symbol completeness |
| libCrane tbd | libcrane.tbd (+ rootless, converted to TBD v4 YAML because the linker ignored v5 JSON; original kept as libcrane.v5.tbd.bak) from Crane-Resources 3327644; libCrane.h copied to /home/claude/theos/include/libCrane.h only (local, C1 approval; not in git); rootless libcrane.tbd install-name is `@rpath/libcrane.dylib`, matching the original libcrane.v5.tbd.bak (line 80 `@rpath/libcrane.dylib`): no mismatch | links in temp build | runtime, stub completeness |

## T3 packaging evidence (orchestrator-run in a TEMP copy /home/claude/work/t3v with throwaway Tweak.xm, src/GLCraneProvider.m and a root Ghostlify.plist filter; none of those throwaways are in the repo)
Command: `make package FINALPACKAGE=1` as user `claude`. Result: built `packages/com.timigami.ghostlify_0.0.1_iphoneos-arm64.deb`; dylib is a universal Mach-O (arm64 + arm64e). `dpkg-deb -c` files:
```
-rwxr-xr-x 0/root 149344 var/jb/Library/MobileSubstrate/DynamicLibraries/Ghostlify.dylib
-rw-r--r-- 0/root    280 var/jb/Library/MobileSubstrate/DynamicLibraries/Ghostlify.plist
-rw-r--r-- 0/root    511 var/jb/Library/libSandy/Ghostlify.plist
```
`dpkg-deb -f`: Package com.timigami.ghostlify, Version 0.0.1, Architecture iphoneos-arm64, Depends firmware (>= 15.0), ellekit, com.opa334.libsandy (>= 1.1.6).
RESOLVED by D-007 (root Ghostlify.plist approved and created). Original blocker: Theos requires the filter plist at repo ROOT (`Ghostlify.plist` or `Filter.plist`, tweak.mk:36-43), which is outside WRITE_SCOPE. At that time not created; the in-repo `make package` also needs T4 files. Proposed content: Filter -> Bundles -> [com.apple.UIKit].
arm64e: links, but ld warns "built with an incompatible arm64e ABI compiler" for arm64e objects (clang 11.1.0). Built, NOT tested; not dropped.
NOT tested: install on device, sandyd extension grant, ElleKit load path, `ellekit` package id.

## Idea-Killer verdict
PROCEED with conditions (product-lead, read-only, docs-only evidence; nothing verified on network/device).
- C1: Overlord decides D-003 (Crane-Resources license) before any libCrane.h enters git; default = local-only under $THEOS.
- C2: Overlord approves fakeroot, rsync, libplist/libtool and building ldid; until then only host-test tasks are buildable.
- C3: Task 1 records ownership/consent scope: profiles apply only to user-chosen Crane containers; no per-app target lists, no jailbreak-detection hiding.
Top risks: libSandy/Crane XPC timing at launch (mixed answers within one process violate FR-5); license gap; arm64e untestable on iPhone 8 (clang 11.1 age); spoof leaks via sysctl MIB/syscalls; nothing on-device tested.
