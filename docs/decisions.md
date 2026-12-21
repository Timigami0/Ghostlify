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

Scope of `AllowedProcesses = ["*"]` (C3: no per-app target lists): any process that calls `libSandy_applyProfile("Ghostlify")` is granted a sandbox extension. The only extension in the profile is a mach lookup of `com.opa334.cranehelperd.xpc`. It grants nothing else (no file, iokit or posix_ipc extension). It is broad in who may ask, narrow in what is granted. Which containers are actually spoofed is decided by Crane at runtime, not by this plist.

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
- Phase 2 UI is what writes these keys; Phase 1 has no writer, so until then a container only spoofs if the keys are written by hand or by another tool.
- Order guarantee in code: `libSandy_works()` then `libSandy_applyProfile("Ghostlify") == kLibSandySuccess` before any CraneManager call; failure => GL_PROVIDER_ERROR => passthrough.

## D-010 Phase 1 injection gate and routing (T4)
- `gl_should_inject` (src/GLProcess.c): only processes whose main bundle path ends in `.app` (rejects `.appex` extensions and daemons) and whose bundle id is non-empty, <= 255 bytes, not `com.apple.springboard` and not under `com.apple.`. Fail closed: Apple system apps are skipped in Phase 1 (deliberate, not tested on device).
- Profile is resolved once per process in `%ctor`, on a background queue with a 500 ms bounded wait. Timeout or passthrough => no hook is installed, and that decision is final for the process lifetime (a late result only touches a heap context, never globals read by hooks). Cost: up to 500 ms added to launch of an injected app in the worst case. NOT tested on device.
- Logs use fixed event codes via os_log (`skip`, `passthrough`, `active`, and provider error codes); no bundle id, container id or profile value is logged.
