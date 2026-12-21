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
- FR-1 Per-container device-model + iOS-version spoof profiles, read from full Crane (com.opa334.crane on Havoc, NOT Crane Lite).
- FR-2 Crane access via libCrane (`_LIBRARIES += crane`, `libCrane.h`), behind a provider interface so host unit tests run without a device.
- FR-3 libSandy profile plist under `layout/Library/libSandy/` granting `com.apple.app-sandbox.mach` lookup for `com.opa334.cranehelperd.xpc` (rootless lookup path /var/jb/Library/libSandy/ confirmed in libSandy README; code check done: see D-006).
- FR-4 Spoof APIs: MGCopyAnswer, uname, sysctlbyname, UIDevice, NSProcessInfo.
- FR-5 Profile tuples must be internally consistent: hardware model, machine string and OS version never contradict across all 5 APIs.
- FR-6 Fail closed to passthrough (no spoofing) when Crane, libSandy or the profile is missing/invalid.

## Out of scope
No Crane Lite; no DRM / anti-fraud evasion or app-specific bypass targeting; no paid account or deploy actions.

## Open items
- Verify rootless libSandy lookup path in libSandy source (README only so far). DONE: closed by D-006 (source-verified; on-device NOT verified).
- Crane-Resources license gap: Overlord sign-off needed before libCrane.h enters git.
- arm64 vs arm64e behaviour differences on-device.
- Exact process allow-list (`AllowedProcesses`) for the libSandy profile: decided: `["*"]` (C3, no per-app lists), see D-006; the grant is only the Crane helper mach lookup.
