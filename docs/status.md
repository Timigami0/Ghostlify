DAY RUN 1/5: T1 ACCEPTED, T2 ACCEPTED (64fe9c9); T3 ACCEPTED after 2 rejects plus one Overlord-approved final fix (d68aed8); T4 ACCEPTED (ebcd277); T5 ACCEPTED (0742383); T6 ACCEPTED (0e82122); T7 ACCEPTED (docs-only).
DAY RUN 2/5: T7 docs/ui-spec.md (Phase 2 spec, nothing implemented) ACCEPTED, 0 rejects. Run stopped after T7; pushes 3 of 4 after the batched push (commit hash of the final commit in `git log`).
DAY RUN 3/5: Host tests (`make -f Makefile.host clean && make -f Makefile.host test`, orchestrator re-run after T4): test_profile 745, test_provider 85, test_consistency 1795, test_failclosed 24, test_process 22, test_router 2348 checks, 0 failed.
DAY RUN 4/5: Device build passes in a copy (`make package FINALPACKAGE=1`, -Werror, arm64 + arm64e); the in-repo build was NOT run. NOTHING tested on-device (Dopamine install, XPC, hooks).
DAY RUN 5/5: Biggest open items: no on-device test; Section C blocker (no Phase 1 writer for `ghostlify.machine` / `ghostlify.osVersion`, Crane persistence UNVERIFIED); arm64e ABI warning (clang 11.1.0); package IDs `com.opa334.crane`, `com.opa334.libsandy`, `ellekit` UNVERIFIED.

# Status

Phase: DAY RUN, Phase 1 code (host-testable C core, router, process gate, `Tweak.xm`, `src/GLCraneProvider.{h,m}`) is written and compiles on the device toolchain; host tests are green; on-device behaviour is NOT tested. Phase 2 UI (T7 spec) is pending.

## Tasks and reject log
| Task | State | Commit | reject_count | Verdict |
|---|---|---|---|---|
| T1 provider interface + profile table | ACCEPTED | 64fe9c9 | 0 | Checker ACCEPTED; mutation check RED->GREEN |
| T2 host tests + mutation checks | ACCEPTED | 64fe9c9 | 0 | Checker ACCEPTED; 3 mutation checks RED->GREEN |
| T3 packaging | ACCEPTED | 4070ded (first attempt, blocked), 1fd6ef4 (retry), d68aed8 (T3-final) | 2, then one Overlord-approved final fix | First two attempts REJECTED (reject_count 2, task was BLOCKED); Overlord approved ONE final targeted fix (six edits plus Decision 4); fresh Checker ACCEPTED d68aed8 |
| T4 hooks + routing | ACCEPTED | ebcd277 | 0 | Checker ACCEPTED (non-blocking findings N1-N3, N6 below) |
| T5 on-device smoke-test checklist | ACCEPTED | 0742383 | 0 | Checker ACCEPTED; 79 rows, all Result cells blank |
| T6 docs reconcile | written, awaiting Checker | not committed at time of writing | 0 | pending |
| T7 Phase 2 UI spec | ACCEPTED (Checker, read-only); docs-only: `git diff --name-only` showed only docs/ files | docs/ui-spec.md; excluded-term grep: hits only under '## Excluded (not in backlog)' (plus benign 'vendor' = Theos dir) | 0 | ACCEPTED |

Pushes: 2 of 4 used. origin has commits up to 4070ded only. Commits 1fd6ef4, d68aed8, ebcd277, 0742383 (and T6) are LOCAL until the T7 batch push (1 push planned, 1 reserve).

## Identity
Login Timigami0 (via `gh api user`); origin Timigami0/Ghostlify; branch claude/brave-ride-svw146. `gh auth status` still reports GH_TOKEN invalid (token is proxy-injected; API calls work). README.md and LICENSE untouched.

## Toolchain (installed as non-root user `claude`, under /home/claude; $THEOS=/home/claude/theos)
Builds are done in rsync copies (e.g. /home/claude/work/t4v) as user `claude`, because the repo checkout is root-owned and Theos runs as `claude`. `make package` was NOT run inside the repo itself.

| Item | Version / rev | Checked | NOT tested |
|---|---|---|---|
| Theos | bdd2cd1d2fb7b749d43e4bd97df2e36fa2343bdd (shallow clone + submodules); install-theos NOT run (it calls sudo apt); steps done manually after reading it | clone OK; `make package FINALPACKAGE=1` succeeds in a copy (T3 and T4 evidence) | `make package` inside the repo checkout itself |
| theos/sdks | 0222fd5413cf4b9af096f37b4621afa2688572f7; only iPhoneOS15.6 and 16.5 SDKs copied | dirs present; Tweak.xm and ObjC sources compile and link against them in the copy build (T4) | running on a device |
| iOS toolchain | L1ghtmann/llvm-project release "latest" x86_64, clang 11.1.0; tarball sha256 a72a7a577e2fbe2838b6b5e9c72034fa7d114af96f0e1d4b016f18730ce4056e | arm64 and arm64e objects, ObjC/Logos compile and link (T4 copy build, `lipo -info` -> arm64 arm64e) | arm64e ABI (ld warns per object), signing on a real device |
| ldid (Procursus) | built from v2.1.5-procursus8 as user `claude` -> $THEOS/bin/ldid (needed `apt install libplist-dev`, approved under C2) | `ldid` prints "Link Identity Editor v2.1.5-procursus8"; used by the `make package` signing step | signing on a real device |
| fakeroot, rsync, libplist-dev, libtool | installed via apt (C2 approved) | `command -v fakeroot rsync` -> /usr/bin/fakeroot, /usr/bin/rsync | n/a |
| libSandy | header in $THEOS/include (rev 9c77311, 1.1.6-4); real dylib NOT buildable (iOS SDK lacks xpc/xpc.h); local TBD v4 stub libsandy.tbd instead (see architecture.md) | stub links in copy builds | real libsandy behaviour, stub symbol completeness |
| libCrane tbd | libcrane.tbd (+ rootless, converted to TBD v4 YAML because the linker ignored v5 JSON; original kept as libcrane.v5.tbd.bak) from Crane-Resources 3327644; libCrane.h exists only locally at /home/claude/theos/include/libCrane.h (local-only, C1 approval; not in git); rootless libcrane.tbd install-name is `@rpath/libcrane.dylib`, matching the original libcrane.v5.tbd.bak (line 80 `@rpath/libcrane.dylib`): no mismatch | links in copy builds | runtime, stub completeness |

## T3 packaging evidence (orchestrator-run in a TEMP copy /home/claude/work/t3v with throwaway Tweak.xm, src/GLCraneProvider.m and a root Ghostlify.plist filter; none of those throwaways are in the repo)
HISTORICAL: this evidence predates the T3-final fix (d68aed8). The `Depends` text below is the OLD control content; `control` Depends was later reduced to `firmware (>= 15.0)` per Decision 4 (D-008). See "T4 evidence" for the current `dpkg-deb -I` output.

Command: `make package FINALPACKAGE=1` as user `claude`. Result: built `packages/com.timigami.ghostlify_0.0.1_iphoneos-arm64.deb`; dylib is a universal Mach-O (arm64 + arm64e). `dpkg-deb -c` files:
```
-rwxr-xr-x 0/root 149344 var/jb/Library/MobileSubstrate/DynamicLibraries/Ghostlify.dylib
-rw-r--r-- 0/root    280 var/jb/Library/MobileSubstrate/DynamicLibraries/Ghostlify.plist
-rw-r--r-- 0/root    511 var/jb/Library/libSandy/Ghostlify.plist
```
`dpkg-deb -f` (HISTORICAL, superseded by D-008): Package com.timigami.ghostlify, Version 0.0.1, Architecture iphoneos-arm64, Depends firmware (>= 15.0), ellekit, com.opa334.libsandy (>= 1.1.6).
RESOLVED by D-007 (root Ghostlify.plist approved and created). Original blocker: Theos requires the filter plist at repo ROOT (`Ghostlify.plist` or `Filter.plist`, tweak.mk:36-43), which is outside WRITE_SCOPE. At that time not created. Filter -> Bundles -> [com.apple.UIKit].
arm64e: links, but ld warns "built with an incompatible arm64e ABI compiler" for arm64e objects (clang 11.1.0). Built, NOT tested; not dropped.
NOT tested: install on device, sandyd extension grant, ElleKit load path, `ellekit` package id.

## T4 evidence
Host tests (orchestrator-run, after T4): `make -f Makefile.host clean && make -f Makefile.host test`
| Binary | Checks | Failed |
|---|---|---|
| test_profile | 745 | 0 |
| test_provider | 85 | 0 |
| test_consistency | 1795 (accepted tuples 115) | 0 |
| test_failclosed | 24 | 0 |
| test_process | 22 | 0 |
| test_router | 2348 | 0 |

Mutation checks (key line reverted, RED, restored byte-identical by sha256, GREEN):
- T1 (worker-run): model compare line -> RED `FAIL tests/test_profile.c:86 ... 672 checks, 2 failed` (test_profile had 672 checks at that time); restored sha256 6b4188...f3d0 identical, GREEN.
- T2: memchr guard -> RED test_profile.c:65 (worker-run); validate call -> RED test_failclosed 15 failed (worker-run); zeroing memset -> RED test_profile 115/117/121/124, test_provider 2 failed, test_failclosed 19 failed (orchestrator-run), restored sha256 5cceb18e...a8d9fd.
- T4 (worker-run): M1 `com.apple.` rejection removed -> test_process 22 checks, 2 failed (lines 15,16); M2 sysctl `<` -> `<=` -> test_router 4 failed (lines 109,110,138,139); M2b NOMEM branch dropped -> 32 failed; M3a patch always printed -> 114 failed; M3b os_patch `>=` -> `>` -> 1 failed (line 157). All restored byte-identical (sha256 equal), tests GREEN with the counts above.

Device build (orchestrator-run, in a copy at /home/claude/work/t4v as user `claude`; NOT in the repo): `make package FINALPACKAGE=1` passes with -Werror. `lipo -info .theos/obj/Ghostlify.dylib` -> "Architectures in the fat file: ... are: arm64 arm64e". Built `com.timigami.ghostlify_0.0.1_iphoneos-arm64.deb`.

Package inspection (worker-run by the T4 Worker; NOT re-run by the orchestrator):
- `dpkg-deb -I`: Depends `firmware (>= 15.0)`, Installed-Size 228.
- `dpkg-deb -c`: var/jb/Library/MobileSubstrate/DynamicLibraries/Ghostlify.dylib (202304 bytes), Ghostlify.plist, var/jb/Library/libSandy/Ghostlify.plist, all 0/root.
- `nm -u`: _libSandy_applyProfile, _libSandy_works, _OBJC_CLASS_$_CraneManager, _MSHookFunction, _MSHookMessageEx, _dlopen, _sysctlbyname, _uname.
- `otool -L`: @rpath/libcrane.dylib, @rpath/libsandy.dylib, @rpath/CydiaSubstrate.framework/CydiaSubstrate. LC_RPATH: /var/jb/Library/Frameworks, /var/jb/usr/lib, @loader_path/.jbroot/...
- arm64e linker warning per object, e.g. "ld: warning: object file ...GLRouter.c...o was built with an incompatible arm64e ABI compiler".

NOT tested (T4): everything on-device (Dopamine install, libSandy grant, Crane XPC, hook behaviour, ElleKit/CydiaSubstrate loading, launch cost of the 500 ms wait); arm64e runtime; in-repo `make package`; sysctl MIB / raw-syscall / screen-bounds leaks (see architecture.md Known leaks); libsandy.tbd symbol completeness; model-table values in `src/GLProfile.c`.

T4 Checker non-blocking open items (carried, none fixed):
- N1: `MGCopyAnswer` is declared with one argument; check for a second `CFDictionaryRef` options argument on device. Forwarding both is zero-risk but not yet changed.
- N2: a late `libSandy_applyProfile` after the 500 ms timeout may still grant the narrow mach extension while the process stays passthrough.
- N3: `sysctlbyname` with a too-small buffer returns ENOMEM without a partial copy (deliberate deviation from real sysctl).
- N6: only `-[UIDevice systemVersion]` is hooked (model and name are not).

## T5 evidence
`docs/smoke-test.md`: 79 rows, all Result cells blank, status NOT RUN. Blocker C1: Phase 1 has no writer for the Crane container keys `ghostlify.machine` / `ghostlify.osVersion`, and Crane persistence of unknown keys is UNVERIFIED; the Overlord must choose a writer before behaviour tests (sections D-F) can run.

## Idea-Killer verdict
PROCEED with conditions (product-lead, read-only, docs-only evidence; nothing verified on network/device).
- C1: Overlord decides D-003 (Crane-Resources license) before any libCrane.h enters git; default = local-only under $THEOS. Status: local-only approved; vendoring into git NOT approved.
- C2: Overlord approves fakeroot, rsync, libplist/libtool and building ldid. Status: APPROVED (installed, see Toolchain).
- C3: Task 1 records ownership/consent scope: profiles apply only to user-chosen Crane containers; no per-app target lists, no jailbreak-detection hiding.
Top risks: libSandy/Crane XPC timing at launch (mixed answers within one process violate FR-5); license gap; arm64e untestable on iPhone 8 (clang 11.1 age); spoof leaks via sysctl MIB/syscalls; nothing on-device tested.
