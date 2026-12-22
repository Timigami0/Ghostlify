## Snapshot
Phase 1.5 on branch claude/phase1-5-hardening, stacked on PR #1 (Phase 1) and intended for a draft PR; nothing is merged.
P1.5-1 (GLSafeRead hardening, N3 and the safe part of N5) ACCEPTED, reject_count 0 (D-014); device behaviour of the change NOT tested.
P1.5-2 (kernel/build string backfill) done with the outcome "nothing backfilled", no verified source (D-015); `control` Depends unchanged.
Device smoke is partial and Overlord-reported on device (iPhone 8, iOS 16.7.15, Dopamine 3.0.13 rootless), not independently verified by Claude: install, probe/set/get/list, plist creation, write-test PERSISTED (daemon read-back only), Opera launch on containers 01 and 02 without Safe Mode.
Still NOT tested: container-02 spoof verification, hooks inside apps, sandboxed store_unreadable, libSandy extension receipt, arm64e runtime, `clear`, kernel/build strings, Sileo IDs for Crane/ElleKit.

## Phase 1.5 (P1.5-1 to P1.5-3)

Device results (Overlord-reported on device, not independently verified by Claude): iPhone 8, iOS 16.7.15, Dopamine 3.0.13 rootless, ElleKit 1.2; installed com.timigami.ghostlify 0.0.1, libSandy 1.1.6-4 (com.opa334.libsandy), full Crane 1.3.18-2. `ghostlifyctl probe --app com.opera.OperaTouch` -> `active_container=DEFAULT`; `set com.opera.OperaTouch --active iPhone14,2 16.5` -> `result=set`; `get` -> `found=yes`, `machine=iPhone14,2`, `marketing=iPhone 13 Pro`, `model=D63AP`, `os_version=16.5.0`; `list` -> `entries=1` (`com.opera.OperaTouch|DEFAULT`); plist `/var/jb/var/mobile/Library/Preferences/com.timigami.ghostlify.plist` created, 430 bytes, mobile:mobile; `probe --write-test` -> `write_test=PERSISTED`, `restore=ok`; Opera launched cleanly on containers 01 (Default) and 02, no Safe Mode alert. Recorded per row in docs/smoke-test.md (C3-C5, C7, C8, C10 and the "Device results (iPhone 8)" section).

T8 Checker items N3-N10 after Phase 1.5 (wording consistent with docs/plan.md "Phase 1.5 backlog"):
| Item | State | Checked | NOT tested |
|---|---|---|---|
| N3 (`O_NONBLOCK` on store `open()`) | RESOLVED in code (P1.5-1, D-014) | host test `tests/test_saferead.c`, 3 mutation checks (below) | device behaviour |
| N4 (unlocked read-modify-write in `GLStoreWrite`) | OPEN | n/a | concurrent CLI runs |
| N5 (`errno=0` print; SIGINT during `--write-test`) | safe part RESOLVED in code (P1.5-1, D-014) | compile only: 2026-12-21 device build (see NOT tested below), `-Werror`, arm64 and arm64e; `main.m` is not host-tested | device behaviour; signal handling of `--write-test` |
| N6 (`applyProfile` Success with the file token alone) | OPEN | n/a | whether the mach grant is issued in sandboxed processes |
| N7 (Crane id charset `[A-Za-z0-9._-]{1,128}`) | PARTIALLY informed: id `DEFAULT` is valid on the device (Overlord-reported); charset otherwise unverified | n/a | ids of other containers (e.g. 01, 02 internal ids not reported) |
| N8 (plist name equals cfprefsd domain) | OPEN | n/a | Phase 2 NSUserDefaults/PreferenceLoader interaction |
| N9 (reader has no owner check) | OPEN | n/a | n/a |
| N10 (probe `PERSISTED` reflects the Crane daemon read-back) | OPEN / documented | `write_test=PERSISTED`, `restore=ok` Overlord-reported | on-disk persistence, re-read after respring |

P1.5-1 evidence (worker-run, Checker ACCEPTED, reject_count 0): host tests `make -f Makefile.host` counts 745 / 85 / 1795 / 24 / 22 / 2348 / 936 / 24 (profile, provider, consistency, failclosed, process, router, store, saferead), 0 failed; the `test_saferead` chmod-000 case is skipped when run as root. Mutation checks on `src/GLSafeRead.c`, each restored byte-identical and GREEN afterwards: remove `O_NONBLOCK` -> FIFO test hung and was killed by `alarm` (RED); `>` -> `>=` -> RED; drop the `S_ISREG` check -> RED.

Release and artifact: GitHub release creation returned 403 (not permitted in this session type). The .deb was delivered via file send: size 24418 bytes, sha256 28d0aaf900765d36c77e89ffd7fea91d0410a8deded92e06b1725d67506cbf3e (v0.0.1 build, code identical to 4705448). Source of these two values: reported by the caller to this worker; not re-computed by this worker.

Push count and PR link for this branch are not recorded here (not known at time of writing); push budget for this phase is 4.

Checked: host tests and mutation checks above (worker-run, Checker ACCEPTED); the device results above exist only as Overlord reports.
NOT tested: container-02 spoof verification (that the profile applied inside the app on container 02, e.g. UIDevice/MG values); hook behaviour inside apps; sandboxed AppStore-process reads / `store_unreadable`; libSandy extension receipt (plist path) in sandboxed processes; arm64e runtime; the `clear` command; kernel/build string spoofing; Sileo IDs for Crane/ElleKit; device behaviour of the P1.5-1 changes (the reported CLI runs used the 0.0.1 build identical in code to 4705448). The P1.5-1 changes are compiled, not run on a device: `make package FINALPACKAGE=1` on 2026-12-21, in a copy of the working tree, passed with `-Werror` for arm64 and arm64e (.deb 24908 bytes, SHA-256 e63dd676893b7f6b4bf5cdb9c28bed77968bf78791439b5db8f5811dd6392a91; the linker warned "incompatible arm64e ABI compiler").

### Run log
- Pre-flight 2026-12-21: pwd /home/user/Ghostlify; origin github.com/Timigami0/Ghostlify; gh login Timigami0; `git fetch --all` ok; PR #1 open and draft (head 4705448, base main); main holds only LICENSE and README.md, so no DEVLOG.md/AGENTS.md merge. The working tree held this run's own uncommitted Phase 1.5 work at pre-flight (not clean; inspected).
- Manager re-ran `make -f Makefile.host test`: 745/85/1795/24/22/2348/936/24 checks, 0 failed (chmod-000 case skipped as root). Reported by the manager; not re-run by the writer of this entry.
- P1.5-1 ACCEPTED, reject_count 0. P1.5-2 ACCEPTED, reject_count 0.
- P1.5-3 rejected twice (reject_count 2, BLOCKED); the Overlord then authorized one more fix round (this one). Its verdict is to be recorded in the PR description.
- NOT tested: container-02 spoof verification; hook behaviour inside apps; sandboxed reads / `store_unreadable`; libSandy extension receipt; arm64e runtime; `clear` command; kernel/build strings; Sileo IDs for Crane and ElleKit.

PHASE 1 CLOSEOUT 1/5: T1-T7 ACCEPTED (baseline 1267914, pushed); T8 (ghostlifyctl + plist store, D-012) ACCEPTED and T9 (MGCopyAnswer second arg, D-011) ACCEPTED, 0 rejects each; T10 (docs) ACCEPTED (reject_count 1: C9 wording, fixed, fresh re-check ACCEPTED); draft PR pending at closeout time (PR #1 has since been opened as a draft).
PHASE 1 CLOSEOUT 2/5: Host tests (`make -f Makefile.host clean && make -f Makefile.host test`, orchestrator-run): test_profile 745, test_provider 85, test_consistency 1795, test_failclosed 24, test_process 22, test_router 2348, test_store 936 (new), all 0 failed. Host tests cover only the pure-C core; Tweak.xm, ghostlifyctl and the ObjC store are not host-tested (compile-only as of Phase 1 closeout; ghostlifyctl and the store have since been partly run on device, see Phase 1.5 section).
PHASE 1 CLOSEOUT 3/5: Pushes: 3 of 4 used before this phase; T8-T10 go in ONE commit and ONE push (the 4th and last), commit hash: see git log / PR (not known at time of writing). Draft PR: pending at closeout time, to be opened after the push (PR #1 has since been opened as a draft); never merged by agents.
PHASE 1 CLOSEOUT 4/5: Device build (orchestrator-run, rsync copy /home/claude/work/t8v, `make package FINALPACKAGE=1`, -Werror, arm64 + arm64e) OK for tweak and ghostlifyctl; in-repo build NOT run. As of Phase 1 closeout (superseded for the commands listed in Phase 1.5 section): NOTHING tested on-device (install, XPC, hooks, ghostlifyctl, plist read in a sandbox).
PHASE 1 CLOSEOUT 5/5: As of Phase 1 closeout (superseded for the commands listed in Phase 1.5 section): Biggest open items: no on-device test; sandboxed read of the Ghostlify plist via libSandy file extension on a /var/jb path UNVERIFIED; Crane key persistence UNVERIFIED (probe NOT run at closeout); package IDs `com.opa334.crane`, `com.opa334.libsandy`, `ellekit` UNVERIFIED; arm64e ABI warning (clang 11.1.0); kernel/build string gap ACCEPTED for Phase 1 (D-013, backfill in docs/plan.md Phase 1.5).

# Status

Phase: PHASE 1 CLOSEOUT (historical record; current work is Phase 1.5, above). Phase 1 code (host-testable C core, router, process gate, `Tweak.xm`, `src/GLCraneProvider.{h,m}`, plist store `src/GLStore*.{h,c,m}`, `tools/ghostlifyctl`) is written and compiles on the device toolchain in a copy; host tests are green; on-device behaviour was NOT tested as of Phase 1 closeout (superseded for the commands listed in Phase 1.5 section). Phase 2 UI (T7 spec, docs/ui-spec.md) is pending.

## Tasks and reject log
| Task | State | Commit | reject_count | Verdict |
|---|---|---|---|---|
| T1 provider interface + profile table | ACCEPTED | 64fe9c9 | 0 | Checker ACCEPTED; mutation check RED->GREEN |
| T2 host tests + mutation checks | ACCEPTED | 64fe9c9 | 0 | Checker ACCEPTED; 3 mutation checks RED->GREEN |
| T3 packaging | ACCEPTED | 4070ded (first attempt, blocked), 1fd6ef4 (retry), d68aed8 (T3-final) | 2, then one Overlord-approved final fix | First two attempts REJECTED (reject_count 2, task was BLOCKED); Overlord approved ONE final targeted fix (six edits plus Decision 4); fresh Checker ACCEPTED d68aed8 |
| T4 hooks + routing | ACCEPTED | ebcd277 | 0 | Checker ACCEPTED (non-blocking findings N1-N3, N6 below) |
| T5 on-device smoke-test checklist | ACCEPTED | 0742383 | 0 | Checker ACCEPTED; 79 rows, all Result cells blank |
| T6 docs reconcile | ACCEPTED (orchestrator baseline: T1-T7 ACCEPTED at 1267914) | 0e82122 (as recorded in the previous status snapshot; hash not re-verified in this run) | 0 | ACCEPTED |
| T7 Phase 2 UI spec | ACCEPTED (Checker, read-only); docs-only: `git diff --name-only` showed only docs/ files | docs/ui-spec.md; excluded-term grep: hits only under '## Excluded (not in backlog)' (plus benign 'vendor' = Theos dir) | 0 | ACCEPTED |
| T8 ghostlifyctl + Ghostlify plist store (D-012) | ACCEPTED (fresh read-only Checker); NOT tested on device as of T8 (some CLI commands run since, see Phase 1.5 section) | in the single T8-T10 commit: see git log / PR (no hash at time of writing) | 0 | ACCEPTED with non-blocking findings N1-N10 (see "T8 Checker open items") |
| T9 MGCopyAnswer second pointer-sized argument (D-011) | ACCEPTED (fresh read-only Checker); NOT host-testable (Tweak.xm compile-only); runtime NOT tested on iOS 16 | same single commit: see git log / PR | 0 | ACCEPTED |
| T10 docs reconcile for T8/T9 | ACCEPTED on fresh re-check after one reject (smoke-test C9 `result=absent` wording contradicted GLStoreFile.m:161; H3 line cites refreshed) | same single commit: see git log / PR | 1 | ACCEPTED |
| Draft PR (Phase 1, PR #1) | pending at Phase 1 closeout (after the final push); since opened as a draft | n/a | n/a | not merged |

Pushes (historical, from the previous phase): 3 of 4 were used before this phase (origin had up to 1267914 at the start of this phase). That phase batched T8-T10 into ONE commit and ONE push, the 4th and last of the Phase 1 budget, followed by a DRAFT PR to main; agents never merge it.

## Identity
Login Timigami0 (via `gh api user`); origin Timigami0/Ghostlify; Phase 1 branch claude/brave-ride-svw146, Phase 1.5 branch claude/phase1-5-hardening. In Phase 1, `gh auth status` reported GH_TOKEN invalid (token is proxy-injected; API calls worked). README.md and LICENSE untouched.

## Toolchain (installed as non-root user `claude`, under /home/claude; $THEOS=/home/claude/theos)
Builds are done in rsync copies (e.g. /home/claude/work/t4v) as user `claude`, because the repo checkout is root-owned and Theos runs as `claude`. `make package` was NOT run inside the repo itself.

| Item | Version / rev | Checked | NOT tested |
|---|---|---|---|
| Theos | bdd2cd1d2fb7b749d43e4bd97df2e36fa2343bdd (shallow clone + submodules); install-theos NOT run (it calls sudo apt); steps done manually after reading it | clone OK; `make package FINALPACKAGE=1` succeeds in a copy (T3 and T4 evidence) | `make package` inside the repo checkout itself |
| theos/sdks | 0222fd5413cf4b9af096f37b4621afa2688572f7; only iPhoneOS15.6 and 16.5 SDKs copied | dirs present; Tweak.xm and ObjC sources compile and link against them in the copy build (T4) | hook behaviour inside apps (the built package was installed and ghostlifyctl ran on device, Overlord-reported) |
| iOS toolchain | L1ghtmann/llvm-project release "latest" x86_64, clang 11.1.0; tarball sha256 a72a7a577e2fbe2838b6b5e9c72034fa7d114af96f0e1d4b016f18730ce4056e | arm64 and arm64e objects, ObjC/Logos compile and link (T4 copy build, `lipo -info` -> arm64 arm64e) | arm64e ABI (ld warns per object) and runtime; tweak dylib load in apps (the ad-hoc signed ghostlifyctl ran on device, Overlord-reported) |
| ldid (Procursus) | built from v2.1.5-procursus8 as user `claude` -> $THEOS/bin/ldid (needed `apt install libplist-dev`, approved under C2) | `ldid` prints "Link Identity Editor v2.1.5-procursus8"; used by the `make package` signing step | dylib signature acceptance in apps (ghostlifyctl ran on device, Overlord-reported) |
| fakeroot, rsync, libplist-dev, libtool | installed via apt (C2 approved) | `command -v fakeroot rsync` -> /usr/bin/fakeroot, /usr/bin/rsync | n/a |
| libSandy | header in $THEOS/include (rev 9c77311, 1.1.6-4); real dylib NOT buildable (iOS SDK lacks xpc/xpc.h); local TBD v4 stub libsandy.tbd instead (see architecture.md) | stub links in copy builds | real libsandy behaviour, stub symbol completeness |
| libCrane tbd | libcrane.tbd (+ rootless, converted to TBD v4 YAML because the linker ignored v5 JSON; original kept as libcrane.v5.tbd.bak) from Crane-Resources 3327644; libCrane.h exists only locally at /home/claude/theos/include/libCrane.h (local-only, C1 approval; not in git); rootless libcrane.tbd install-name is `@rpath/libcrane.dylib`, matching the original libcrane.v5.tbd.bak (line 80 `@rpath/libcrane.dylib`): no mismatch | links in copy builds | provider runtime inside apps, stub completeness (ghostlifyctl's libCrane calls ran on device, Overlord-reported) |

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
NOT tested as of T3: install on device (since done, Overlord-reported), sandyd extension grant, ElleKit load path, `ellekit` package id.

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

NOT tested as of T4 (install has since been done, Overlord-reported; see Phase 1.5 section): everything on-device (Dopamine install, libSandy grant, Crane XPC, hook behaviour, ElleKit/CydiaSubstrate loading, launch cost of the 500 ms wait); arm64e runtime; in-repo `make package`; sysctl MIB / raw-syscall / screen-bounds leaks (see architecture.md Known leaks); libsandy.tbd symbol completeness; model-table values in `src/GLProfile.c`.

T4 Checker non-blocking open items (carried, none fixed at T4; N1 since resolved in code):
- N1: RESOLVED in code by T9 / D-011 (second pointer-sized `options` argument forwarded, Tweak.xm:87-101). Whether the real symbol reads it is UNVERIFIED on iOS 16.7; runtime behaviour NOT tested. (Earlier text: "declared with one argument"; historical.)
- N2: a late `libSandy_applyProfile` after the 500 ms timeout may still grant the narrow mach extension while the process stays passthrough.
- N3: `sysctlbyname` with a too-small buffer returns ENOMEM without a partial copy (deliberate deviation from real sysctl).
- N6: only `-[UIDevice systemVersion]` is hooked (model and name are not).

## T5 evidence
`docs/smoke-test.md`: 79 rows at T5, all Result cells blank, status NOT RUN. HISTORICAL blocker C1 (T5 time): Phase 1 had no writer for the Crane container keys `ghostlify.machine` / `ghostlify.osVersion`. Superseded by D-012 (Overlord Decision 1): `ghostlifyctl` plus the Ghostlify-owned plist is the Phase 1 writer; section C of smoke-test.md now lists its blank rows. Crane persistence of unknown keys stays UNVERIFIED (`ghostlifyctl probe --write-test` NOT run at T5 time; later run on device, Overlord-reported, see Phase 1.5 section). The row count changed after T10; see smoke-test.md for the current table (as of Phase 1 closeout, superseded for the commands listed in Phase 1.5 section: all Result cells were blank; C3-C5, C7, C8, C10 now have Overlord-reported results).

## T8 evidence (ghostlifyctl + Ghostlify plist store, D-012)
Host tests (orchestrator-run): `make -f Makefile.host clean && make -f Makefile.host test`
| Binary | Checks | Failed |
|---|---|---|
| test_profile | 745 | 0 |
| test_provider | 85 | 0 |
| test_consistency | 1795 | 0 |
| test_failclosed | 24 | 0 |
| test_process | 22 | 0 |
| test_router | 2348 | 0 |
| test_store (new, covers `src/GLStore.c` id validator and key builder only) | 936 | 0 |

Mutation checks on `src/GLStore.c` (worker-run; key line reverted, RED, restored, GREEN):
- (a) allow `|` in ids -> test_store RED, 6 failed (tests/test_store.c lines 31, 34, 79, 81, 87, 112).
- (b) id length bound +1 -> RED, 3 failed (lines 42, 66, 68).
- (c) remove memset-on-failure -> RED, 401 failed (lines 87, 95, 97, 105).
- `src/GLStore.c` sha256 90281635306884dd583384ca9091444fb2354c390c4103b46faa13b80a29a3e4 identical before and after the three mutations; all GREEN after restore.

Device build and package (orchestrator-run as user `claude`, in the rsync copy /home/claude/work/t8v; NOT in the repo): `make package FINALPACKAGE=1` OK with -Werror for arm64 and arm64e, for the tweak and for ghostlifyctl. `dpkg-deb -f ... Depends` -> `firmware (>= 15.0)`. `dpkg-deb -c`:
```
var/jb/Library/MobileSubstrate/DynamicLibraries/Ghostlify.dylib  (204064 bytes)
var/jb/Library/MobileSubstrate/DynamicLibraries/Ghostlify.plist  (302)
var/jb/Library/libSandy/Ghostlify.plist                           (758)
var/jb/usr/bin/ghostlifyctl                                       (169552)
```
all owner 0/root. `lipo -info` -> arm64 arm64e for both `Ghostlify.dylib` and `ghostlifyctl`. The arm64e linker ABI warning persists (clang 11.1.0). Latest .deb in the copy: `/home/claude/work/t8v/packages/com.timigami.ghostlify_0.0.1_iphoneos-arm64.deb` (24418 bytes). rsync copies are not in git and vanish with the container. The repo contains no libCrane.h, .tbd, .deb, .theos or packages (orchestrator-run `git status -uall` grep).

Checker: fresh read-only Checker ACCEPTED, reject_count 0.

NOT tested (T8, as of Phase 1 closeout; superseded for the commands listed in Phase 1.5 section): every ghostlifyctl command on a device (`probe`, `probe --app`, `probe --app --write-test`, `set`, `get`, `list`, `clear`, `--active`); the ObjC store reader and writer (`src/GLStoreFile.m`); the libSandy file extension on the `/var/jb/...` path; Crane key persistence; the provider's plist fallback; the Preferences directory existing and its owner/mode; entitlements or run-as user for the CLI (built CLI has none). Host tests do NOT cover `GLStoreFile.m`, `main.m` or the provider.

## T8 Checker open items (as recorded at T8: non-blocking, none fixed then; current state is in the Phase 1.5 table above)
- N1: docs/decisions.md D-006 text "grants nothing else (no file...)" is superseded by D-012 (annotated there, not deleted).
- N2: smoke-test B7 expected one mach extension; the profile now has TWO (mach plus file read of `/var/jb/var/mobile/Library/Preferences/com.timigami.ghostlify.plist`). B7 updated in this change; on-device NOT tested.
- N3: `GLStoreFile.m` `open()` lacks `O_NONBLOCK`; a FIFO planted at the plist path would block the bounded background thread (needs write access to mobile Preferences). Candidate small task (Phase 1.5).
- N4: read-modify-write in `GLStoreWrite` is unlocked; two concurrent CLI runs can lose an update (debug tool).
- N5: `ghostlifyctl` `map_store_result` prints `errno=0` for UNREADABLE from `get`/`list`; SIGINT during `--write-test` skips the restore. Candidate small task (Phase 1.5).
- N6: `libSandy_applyProfile` returns Success if at least one token is issued, so with the file token alone Success no longer proves the mach extension was granted.
- N7: Crane container ids outside `[A-Za-z0-9._-]{1,128}` are silently not spoofed (provider maps BAD_ARG to NONE); the real id format is UNKNOWN.
- N8: the plist file name equals the cfprefsd domain `com.timigami.ghostlify`; a Phase 2 NSUserDefaults or PreferenceLoader use would rewrite the file.
- N9: the reader has no owner check on the plist.
- N10: probe `PERSISTED` is what the Crane daemon returns on read-back, not proof of on-disk persistence; re-read after a respring.

## T9 evidence (MGCopyAnswer second pointer-sized argument, D-011)
Not host-testable: `Tweak.xm` is compile-only on the host. Worker-run evidence:
- Logos output contains `static CFTypeRef hook_MGCopyAnswer(CFStringRef key, void *options)` and `return orig_MGCopyAnswer(key, options)` (source: Tweak.xm:89-100).
- arm64 disassembly (llvm-objdump): x1 is saved at entry and restored before the `blr` to the original. The arm64e slice was NOT disassembled.
- The reverted HEAD version (examined as a copy only) differed as expected.
Checker: fresh read-only Checker ACCEPTED, reject_count 0.
NOT tested (T9): whether the real `MGCopyAnswer` on iOS 16.7 reads a second argument; hook behaviour at runtime; arm64e; internal-caller bypass (`MGCopyAnswer_internal`). No host mutation check exists for this row because it is not host-testable.

## Idea-Killer verdict
PROCEED with conditions (product-lead, read-only, docs-only evidence; at Gate 1 nothing had been verified on network/device).
- C1: Overlord decides D-003 (Crane-Resources license) before any libCrane.h enters git; default = local-only under $THEOS. Status: local-only approved; vendoring into git NOT approved.
- C2: Overlord approves fakeroot, rsync, libplist/libtool and building ldid. Status: APPROVED (installed, see Toolchain).
- C3: Task 1 records ownership/consent scope: profiles apply only to user-chosen Crane containers; no per-app target lists, no jailbreak-detection hiding.
Top risks: libSandy/Crane XPC timing at launch (mixed answers within one process violate FR-5); license gap; arm64e untestable on iPhone 8 (clang 11.1 age); spoof leaks via sysctl MIB/syscalls; nothing on-device tested at Gate 1 (a partial smoke run has happened since, Overlord-reported; see Phase 1.5 section).
