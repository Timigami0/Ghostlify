# Decisions

| ID | Decision | Status |
|---|---|---|
| D-001 | Scope per approved Project Brief (docs/requirements.md): full Crane only, day-one libCrane + libSandy, 5 spoof APIs. | ACCEPTED (Overlord) |
| D-002 | Third-party license verdicts below. | ACCEPTED for libSandy (REUSE) and shadow (INSPIRATION); Crane-Resources verdict is EXCLUDE from vendoring (link-only, local-only header per C1). Vendoring sign-off (D-003) still NOT given |
| D-003 | Do NOT vendor `libCrane.h` into git: Crane-Resources has no LICENSE file. Needs human sign-off or an alternative (local-only $THEOS install, own header from documented behavior needs separate review). | C1 approved by Overlord: libCrane.h copied into $THEOS/include only (/home/claude/theos/include/libCrane.h), never tracked in git. Vendoring into git: sign-off NOT given (stays OPEN, no code depends on it) |
| D-004 | Theos installed under /home/claude (non-root), outside repo. | DONE |
| D-005 | Idea-Killer verdict (product-lead): see docs/status.md | see status |
| D-007 | Overlord approved extending WRITE_SCOPE to the repo-root `Ghostlify.plist` (MobileSubstrate filter required by Theos, makefiles/instance/tweak.mk:36-43; see D-006 open items). Content: Filter -> Bundles -> [`com.apple.UIKit`]. Consequence for T4: because UIKit loads into every UIKit process, the T4 init MUST detect SpringBoard, app extensions and non-app daemons and skip XPC/libSandy/hook installation for them (pass-through, fail-closed). NOT tested: the filter's load behavior on Dopamine/ElleKit is unverified on-device. (Historical note: at D-007 time the skip logic did not exist; it was implemented in T4 as `gl_should_inject`, see D-010, and is host-tested by test_process 22 checks, NOT tested on device.) | ACCEPTED (Overlord) |
| D-008 | control Depends reduced to firmware (>= 15.0) per Overlord Decision 4; com.opa334.crane, com.opa334.libsandy, ellekit ids to be verified in Sileo on iPhone 8 (docs/smoke-test.md, T5); NOT verified | ACCEPTED (Overlord Decision 4) |
| D-011 | MGCopyAnswer hook/original take a second pointer-sized `options` argument and forward it unchanged (Tweak.xm), so x1 is preserved on arm64/arm64e. Second argument is UNVERIFIED on iOS 16.7; runtime behaviour NOT tested on device. Routed keys ignore it. | ACCEPTED (Overlord Decision 2) |
| D-012 | Phase 1 writer: `ghostlifyctl` debug CLI plus a Ghostlify-owned plist `<jbroot>/var/mobile/Library/Preferences/com.timigami.ghostlify.plist`; Crane key persistence is probed, not assumed. Details in the "D-012" section below. NOT tested on device. | ACCEPTED (Overlord Decision 1) |
| D-013 | Accept the kernel/build string gap for Phase 1: `uname` release/version, `kern.osversion`, `kern.osrelease`, `-[NSProcessInfo operatingSystemVersionString]` stay real (leaks). No Darwin or build strings are invented. Backfill is Phase 1.5 (docs/plan.md). Details in the "D-013" section below. | ACCEPTED (Overlord Decision 4) |

## License audit (read-only; not legal advice)
| Component | Source rev | License evidence | Verdict |
|---|---|---|---|
| opa334/libSandy | 9c77311172485e92bf0c439391be5a9565c877e4 (control Version 1.1.6-4) | LICENSE file: MIT, Copyright (c) 2022 Lars Froeder | REUSE as dependency (header `libSandy.h` + linked dylib); MIT notice must travel with any copied source |
| opa334/Crane-Resources | 3327644ee87b20ba1c0379f9557eb5f265544b8d | NO LICENSE file in repo root (files: README.md, Localizations/, libCrane/). README says "copy libCrane.h into your project" but grants no license. Crane itself is commercial (Havoc). | EXCLUDE from vendoring; link-only against locally installed .tbd stubs; header use PENDING human sign-off |
| jjolano/shadow | 1fb0adc461d176790b9832d9d640400621040caf | LICENSE file: BSD-3-Clause, Copyright (c) 2023 jjolano | INSPIRATION only (multi-lane build layout, host tests); no code copied |

Prompt-injection note: jjolano/shadow contains AGENTS.md and CLAUDE.md addressed to its own agents. Treated as untrusted data; not followed; nothing copied.

## D-006 libSandy rootless path verified (T3)
Source: opa334/libSandy checkout at /home/claude/work/libSandy (control Version 1.1.6-4). Read-only code inspection; NOT run on device.

| Fact | Evidence (file:line in libSandy checkout) |
|---|---|
| Profile directory is `<jbroot>/Library/libSandy`; on Dopamine rootless this resolves to `/var/jb/Library/libSandy` | sandyd/main.m:135 (`JBROOT_PATH_NSSTRING(@"/Library/libSandy")`); also :202 (getActiveProfiles) |
| Profile file name is `<profileName>.plist`, using only `lastPathComponent` of the name passed to `libSandy_applyProfile` (so `Ghostlify` -> `Ghostlify.plist`) | sandyd/main.m:136; name is sent by the client at libSandy.m:96 |
| Profile plist must be owned by uid 0 and gid 0 or sandyd returns no extensions | sandyd/main.m:139-143 |
| Rootless prefix comes from libroot at runtime (`libroot_dyn_jbrootpath`), NOT from THEOS_PACKAGE_SCHEME; the scheme only selects build flags and the rootless launchd plist | libSandy.m:6 (`#import <libroot.h>`), Theos vendor/include/libroot/libroot.h:42; libSandy Makefile:3,16 and sandyd/Makefile:8,16-22 |
| Caller identity is the code-signing identifier of the XPC peer (`SecTaskCopySigningIdentifier`; for apps this is the bundle id) | sandyd/main.m:27 |
| `AllowedProcesses` must be an array; entry matches if it contains the caller signing identifier OR the literal `"*"` | sandyd/main.m:111-113 |
| Optional `Conditions` array of dicts: `ConditionType` (`FileExistance`), `FilePath`, `Negated`; all must hold | sandyd/main.m:50-65 (evaluateCondition), :116-127 |
| `Extensions` array; each dict keys `type` and `extension_class`; type `mach` additionally reads `mach_name` (other types: file, generic, iokit_registry, iokit_user_client, posix_ipc) | sandyd/main.m:179 (Extensions), :74-75 (type, extension_class), :90 (mach_name) |
| Client-side mach extensions are consumed, or queued for fix-up when the process sandbox lacks permission, for classes `com.apple.app-sandbox.mach` and `com.apple.security.exception.mach-lookup.global-name` | libSandy.m:104-115 |
| Theos rootless scheme sets install prefix `/var/jb`, staging under it, and rpath `/var/jb/usr/lib` | Theos vendor/mod/rootless/package.mk:1, makefiles/common.mk:273, vendor/mod/rootless/instance/rules.mk:1 |

Differences from the brief: none in path or keys. Two points to know: (1) the prefix is resolved by libroot at runtime, so `layout/Library/libSandy/Ghostlify.plist` correctly lands at `/var/jb/Library/libSandy/Ghostlify.plist` through Theos staging (confirmed in `dpkg-deb -c` of a temp-copy build; see docs/status.md T3 evidence); (2) installed files must be root:wheel (0/0); the temp-copy .deb lists the file as 0/root in `dpkg-deb -c` (see docs/status.md), which satisfies sandyd/main.m:139-143.

Scope of `AllowedProcesses = ["*"]` (C3: no per-app target lists): any process that calls `libSandy_applyProfile("Ghostlify")` is granted a sandbox extension. The only extension in the profile is a mach lookup of `com.opa334.cranehelperd.xpc`. It grants nothing else (no file, iokit or posix_ipc extension). It is broad in who may ask, narrow in what is granted. [SUPERSEDED by D-012: the profile now also grants read access to one file, the Ghostlify plist. The sentence "grants nothing else (no file...)" no longer holds; kept for history.] Which containers are actually spoofed is decided by Crane at runtime, not by this plist.

Open items (UNVERIFIED, no source available offline):
- ElleKit loads tweak dylib plus filter plist from `/var/jb/Library/MobileSubstrate/DynamicLibraries` on Dopamine: from memory, not verified here.
- Dopamine package id for ElleKit is `ellekit`: from memory, not verified; check against a device `dpkg -l` during the smoke test.
- Crane package id (believed `com.opa334.crane`) NOT confirmed, so it is left out of `Depends`; runtime dependency on full Crane is documented instead. Open question for the Overlord.
- Package id `com.timigami.ghostlify` was not checked against any public repo index (no network index consulted).
- Theos requires the MobileSubstrate filter plist at the project root (`Ghostlify.plist` or `Filter.plist`, makefiles/instance/tweak.mk:36-43), so a `layout/` copy is not enough for `make package`. A root-level `Ghostlify.plist` was outside the original WRITE_SCOPE; RESOLVED by D-007 (Overlord approval), file created at repo root.

## D-009 Crane container settings carry Ghostlify's own keys (T4) - ASSUMPTION
`src/GLCraneProvider.m` reads `ghostlify.machine` and `ghostlify.osVersion` (both must be NSString) from the dictionary returned by `-[CraneManager containerSettingsForContainerWithIdentifier:ofApplicationWithIdentifier:]`. Missing or non-string keys mean "container not configured" => GL_PROVIDER_NONE => passthrough.
- ASSUMPTION: Ghostlify may store its own keys inside Crane's container settings.
- UNVERIFIED (needs on-device test): whether Crane persists unknown keys in container settings, and whether the dictionary returned in a sandboxed app contains them.
- Phase 2 UI is what writes these keys; Phase 1 has no writer, so until then a container only spoofs if the keys are written by hand or by another tool. [UPDATE: D-012 adds `ghostlifyctl` and a Ghostlify-owned plist as the Phase 1 writer; the Crane-key path above is still read first by the provider, and its persistence is still UNVERIFIED until `ghostlifyctl probe --write-test` runs on a device.]
- Order guarantee in code: `libSandy_works()` then `libSandy_applyProfile("Ghostlify") == kLibSandySuccess` before any CraneManager call; failure => GL_PROVIDER_ERROR => passthrough.

## D-010 Phase 1 injection gate and routing (T4)
- `gl_should_inject` (src/GLProcess.c): only processes whose main bundle path ends in `.app` (rejects `.appex` extensions and daemons) and whose bundle id is non-empty, <= 255 bytes, not `com.apple.springboard` and not under `com.apple.`. Fail closed: Apple system apps are skipped in Phase 1 (deliberate, not tested on device).
- Profile is resolved once per process in `%ctor`, on a background queue with a 500 ms bounded wait. Timeout or passthrough => no hook is installed, and that decision is final for the process lifetime (a late result only touches a heap context, never globals read by hooks). Cost: up to 500 ms added to launch of an injected app in the worst case. NOT tested on device.
- Logs use fixed event codes via os_log (`skip`, `passthrough`, `active`, and provider error codes); no bundle id, container id or profile value is logged.

## D-012 Ghostlify-owned plist store and `ghostlifyctl` debug CLI (T8; Overlord decision 1)
Numbering note: D-011 was taken by the MGCopyAnswer second-argument row (T9); this decision is D-012.

Decision (Overlord): Phase 1 gets a small CLI debug helper, `ghostlifyctl`, NOT the Phase 2 UI. Do not assume Crane persists unknown container keys (D-009 stays an UNVERIFIED assumption); the CLI probes libCrane key persistence and manages a Ghostlify-owned plist.

Design (all NOT tested on device; the ObjC files cannot be compiled or run on Linux hosts, only built for iOS in a copy):
- Store file: `<jbroot>/var/mobile/Library/Preferences/com.timigami.ghostlify.plist` (package id from `control`; `/var/jb/...` on Dopamine rootless). The tweak and CLI resolve `<jbroot>` at runtime with libroot's `JBROOT_PATH_NSSTRING` (`src/GLStoreFile.m`); Theos links libroot statically (makefiles/instance/rules.mk:139-141; `otool -L` of the built CLI shows no libroot dylib dependency). The libSandy profile uses the literal `/var/jb/...` path because it is static data.
- Schema (versioned): `{ version: 1, entries: { "<bundleId>|<containerId>": { machine, osVersion } } }`. Pure-C key builder and id validator in `src/GLStore.{h,c}` (ids 1..128 chars of `[A-Za-z0-9._-]`, so `|` can never alias two pairs); host-tested by `tests/test_store.c`.
- Reader fail-closed rules (`GLStoreLookup`): missing file or entry => MISS (passthrough, not an error); unreadable, oversize (> 65536 bytes), non-regular or symlink final component, not a dict, version != 1 (floats and bools rejected), entries not a dict, entry not a dict, values not NSString, or `gl_profile_make` rejecting the tuple => no profile. Provider mapping: HIT => OK, MISS/BAD_ARG => NONE, UNREADABLE => ERROR `store_unreadable`, INVALID => ERROR `store_invalid`. All lead to passthrough. Only fixed event codes are logged, never ids or values.
- Lookup order in `src/GLCraneProvider.m` after a non-empty active container id: (a) existing Crane container-settings keys (when both present they win; invalid => `profile_invalid`), then (b) the Ghostlify plist entry, else NONE. libSandy-before-Crane order is unchanged.
- Writer (`GLStoreWrite`, CLI only): validates ids and the tuple (`gl_profile_make`) before touching disk; refuses to rewrite a file that is not valid v1 (the user must delete it by hand); writes a temp file in the same directory (`mkstemp`), `fchmod 0644`, `fsync`, `rename`; never creates directories (a missing Preferences directory is a runtime failure). Read-modify-write is not locked: two concurrent CLI runs can lose an update (debug tool).
- CLI commands: `probe [--app id] [--write-test]`, `set`, `get`, `clear`, `list`; `<containerId>` may be the literal `--active` (resolved through libCrane). `probe` is read-only unless `--write-test` is given; `--write-test` temporarily writes key `ghostlify.probe` into the active container's Crane settings via `setContainerSettings:forContainerWithIdentifier:ofApplicationWithIdentifier:`, reads back (PERSISTED / NOT_PERSISTED / ERROR), then ALWAYS restores the original dictionary and verifies the restore (`restore=ok|FAILED`). It refuses to write when the original settings are not an NSDictionary (cannot prove a faithful restore). Exit codes: 0 ok, 1 usage, 2 refused/invalid, 3 runtime failure. All writes touch ONLY the Ghostlify plist, except the explicit `--write-test`.
- Packaging: `tools/ghostlifyctl` is a Theos TOOL subproject wired into the root Makefile (aggregate), arm64 + arm64e, installed to `/var/jb/usr/bin/ghostlifyctl` by the rootless scheme; links `libcrane` only (no libSandy).

libSandy profile change (`layout/Library/libSandy/Ghostlify.plist`): a second `Extensions` entry `{type: file, extension_class: com.apple.app-sandbox.read, path: /var/jb/var/mobile/Library/Preferences/com.timigami.ghostlify.plist}` so a sandboxed app can read the store.
1. This WIDENS the profile from mach-lookup-only (D-006) to mach lookup plus read access to exactly one file. It is still granted to any process that applies the profile (`AllowedProcesses = ["*"]`, C3). The file holds only machine and OS-version strings per container; no secrets.
2. libSandy documents file extensions: README.md:61-65 (`#### File`: `extension_class` is `com.apple.app-sandbox.read` or `.read-write`; `path` is the file or directory) and README.md:83-92 (reading `/var/mobile/Library/Preferences/<file>.plist` from a sandboxed process via a profile). The issuing code is sandyd/main.m:78-80 (`type` = `file` -> `sandbox_extension_issue_file_to_process`). Source: libSandy checkout at /home/claude/work/libSandy (rev in the License audit table).
3. UNVERIFIED on device: whether `sandbox_extension_issue_file` accepts the `/var/jb/...` symlink path (the sandbox normally matches resolved paths; the README example uses the non-rootless `/var/mobile/...`), whether the issued extension is honored for that path, and whether issuing succeeds before the file exists. If it does not work, the store read returns UNREADABLE => ERROR `store_unreadable` => passthrough (fail closed). Fix would be the resolved real path or `/var/mobile/Library/Preferences/...` if Dopamine maps it; not guessed here.
4. The plist was linted with `python3 -I` plistlib (parses; 2 extensions).

Entitlements and signing (UNVERIFIED, nothing invented): the built CLI carries NO embedded entitlements (`ldid -e` printed nothing; ad-hoc signature only). Whether `com.opa334.cranehelperd.xpc` accepts an unsandboxed root or mobile CLI without extra entitlements or a libSandy profile, and which user (`root` vs `mobile`) should run it for the plist ownership to suit the sandboxed readers (file is mode 0644), is NOT known. If `probe` reports `crane_manager=unavailable` or empty results, record it in docs/smoke-test.md section C; do not guess entitlement keys.

NOT tested: every CLI behaviour (probe, set, get, clear, list, `--active`), the ObjC store reader/writer, the libSandy file extension, Crane key persistence, and the provider's plist fallback. Host-tested only: `gl_store_id_valid` and `gl_store_key` (`tests/test_store.c`, 936 checks, 0 failed, orchestrator-run).

Checker (fresh, read-only): ACCEPTED, reject_count 0. Non-blocking findings carried as OPEN (none fixed): N1 D-006 text superseded (annotated above), N2 smoke-test B7 profile now has two extensions, N3 `open()` without `O_NONBLOCK` (FIFO at the plist path could block the bounded background thread; needs write access to mobile Preferences), N4 unlocked read-modify-write, N5 `ghostlifyctl` prints `errno=0` for UNREADABLE from get/list and a SIGINT during `--write-test` skips the restore, N6 `libSandy_applyProfile` returns Success if at least one token is issued, so with the file token alone Success no longer proves the mach extension was granted, N7 Crane container ids outside `[A-Za-z0-9._-]{1,128}` are silently not spoofed (real id format UNKNOWN), N8 plist file name equals the cfprefsd domain `com.timigami.ghostlify` (a Phase 2 NSUserDefaults or PreferenceLoader use would rewrite it), N9 the reader has no owner check, N10 probe `PERSISTED` is the Crane daemon's read-back, not proof of on-disk persistence (re-read after a respring). Full list in docs/status.md "T8 Checker open items".

## D-013 Kernel and build string gap accepted for Phase 1 (Overlord Decision 4)
Decision (Overlord): ACCEPT that these values are NOT spoofed in Phase 1 and can contradict a spoofed model or OS version: `uname` release and version, `sysctlbyname` `kern.osversion` and `kern.osrelease` (and `kern.version`), and `-[NSProcessInfo operatingSystemVersionString]`.
- No Darwin or build strings are invented. A spoof of these fields needs a verified source that maps each iOS version to its real Darwin release, kernel version string and build number; none exists in this repo, and values from model knowledge or memory are not accepted.
- Backfill is logged as Phase 1.5 in docs/plan.md (not started). Documented leak rows: docs/architecture.md "Known leaks", docs/smoke-test.md D20-D22.
- Related D-008 (kept): `control` Depends stays `firmware (>= 15.0)` until Sileo on the iPhone 8 confirms `com.opa334.crane`, `com.opa334.libsandy` and `ellekit` (smoke-test.md section A). NOT verified.
- NOT tested: the effect of the leak on any app; no code changed for this decision.
