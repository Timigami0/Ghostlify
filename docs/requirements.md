# Requirements

Source: Overlord-approved Project Brief (Gate 1). Facts below marked "Overlord-stated" were NOT independently verified by the agent team.

## Product
Ghostlify: personal-use iOS jailbreak tweak simulating per-container device models (iPhone X through iPhone 15 Pro Max profiles) and iOS versions, synced with full Crane containers.

## Targets
- Primary test device: iPhone 8 (arm64), iOS 16.7.15 (Apple release dated 2026-03-11). Overlord-stated.
- Jailbreak: Dopamine rootless 3.0.13 (supports arm64 iOS 15.0-18.7.1; A12/A13 iOS 15.0-18.7.1 and 26.0-26.0.1; other arm64e iOS 15.0-17.3.1). Overlord-stated.
- Hooking engine: ElleKit.
- Build: `THEOS_PACKAGE_SCHEME = rootless` (/var/jb), `ARCHS = arm64 arm64e`, `TARGET = iphone:clang:latest:15.0`.

## Functional requirements
Status vocabulary: "host-tested" = covered by `make -f Makefile.host test` (counts in docs/status.md "T4 evidence"); "implemented, compile-only" = built by Theos in a copy, never run; "on-device NOT tested" = no device run exists for any FR.

| FR | Requirement | Status |
|---|---|---|
| FR-1 | Per-container device-model + iOS-version spoof profiles, read from full Crane (com.opa334.crane on Havoc, NOT Crane Lite). | Implemented, compile-only (`src/GLCraneProvider.m` reads `ghostlify.machine` / `ghostlify.osVersion`, D-009). Provider interface is host-tested with a fake provider. Since D-012 the provider also reads a Ghostlify-owned plist (`src/GLStoreFile.m`) written by the Phase 1 debug CLI `ghostlifyctl`; the store id validator and key builder are host-tested (test_store 936, 0 failed), the ObjC reader/writer and CLI are compile-only. Crane persistence of unknown keys UNVERIFIED (`ghostlifyctl probe --write-test` NOT run). On-device NOT tested. |
| FR-2 | Crane access via libCrane (`_LIBRARIES += crane`, `libCrane.h`), behind a provider interface so host unit tests run without a device. | Provider interface host-tested (test_provider, test_failclosed). libCrane use is compile-only; `libCrane.h` is local-only under $THEOS (D-003). On-device NOT tested. |
| FR-3 | libSandy profile plist under `layout/Library/libSandy/` granting `com.apple.app-sandbox.mach` lookup for `com.opa334.cranehelperd.xpc` (rootless lookup path /var/jb/Library/libSandy/ confirmed in libSandy README; code check done: see D-006). | Implemented; packaged (`dpkg-deb -c` shows var/jb/Library/libSandy/Ghostlify.plist 0/root, worker-run in T4, orchestrator-run in the T3 temp build). Path verified by source reading only. Since D-012 the profile has a second extension (read access to the Ghostlify plist); its behaviour on the `/var/jb` symlink path is UNVERIFIED. Grants in a sandboxed app on-device NOT tested. |
| FR-4 | Spoof APIs: MGCopyAnswer, uname, sysctlbyname, UIDevice, NSProcessInfo. | Routing logic host-tested (test_router 2348, test_process 22, 0 failed). Hook glue in `Tweak.xm` compile-only. Coverage is partial by design: see docs/architecture.md hook list and Known leaks (e.g. only `-[UIDevice systemVersion]`, `uname` machine only). The uname release/version, kern.osversion/osrelease and `operatingSystemVersionString` gap is ACCEPTED for Phase 1 (D-013), backfill in Phase 1.5. `MGCopyAnswer` forwards a second pointer-sized argument (D-011); whether the real symbol reads it is UNVERIFIED on iOS 16.7. On-device NOT tested. |
| FR-5 | Profile tuples must be internally consistent: hardware model, machine string and OS version never contradict across all 5 APIs. | Tuple validator host-tested (test_profile 745, test_consistency 1795, accepted tuples 115). Cross-API consistency at runtime on-device NOT tested; known leaks can contradict it. Model-table values are from model knowledge, NOT verified. |
| FR-6 | Fail closed to passthrough (no spoofing) when Crane, libSandy or the profile is missing/invalid. | Fail-closed paths host-tested (test_failclosed 24, test_process 22, test_router). On-device behaviour (library load failure, timeout, missing profile) NOT tested. |

## Out of scope
No Crane Lite; no DRM / anti-fraud evasion or app-specific bypass targeting; no paid account or deploy actions.

## Open items
- Verify rootless libSandy lookup path in libSandy source (README only so far). DONE: closed by D-006 (source-verified; on-device NOT verified).
- Crane-Resources license gap: Overlord sign-off needed before libCrane.h enters git. Local-only copy under $THEOS approved (C1); vendoring NOT approved.
- Section C: the former blocker (no Phase 1 writer) is addressed by `ghostlifyctl` and the Ghostlify plist (D-012); it is NOT tested on a device. Crane persistence of unknown keys stays UNVERIFIED (docs/smoke-test.md section C, D-009).
- Kernel/build strings (uname release/version, kern.osversion/osrelease, `operatingSystemVersionString`): gap ACCEPTED for Phase 1 (D-013); backfill is Phase 1.5 in docs/plan.md, not started.
- T8 Checker non-blocking findings N3-N10 (O_NONBLOCK, unlocked read-modify-write, CLI errno print and SIGINT, libSandy Success semantics, id charset, plist name vs cfprefsd domain, owner check, probe PERSISTED meaning) are OPEN; see docs/status.md "T8 Checker open items".
- arm64 vs arm64e behaviour differences on-device (arm64e builds with a linker ABI warning, NOT tested).
- Package IDs `com.opa334.crane`, `com.opa334.libsandy`, `ellekit` UNVERIFIED (smoke-test.md section A, D-008).
- Exact process allow-list (`AllowedProcesses`) for the libSandy profile: decided: `["*"]` (C3, no per-app lists), see D-006; the grant is only the Crane helper mach lookup.
