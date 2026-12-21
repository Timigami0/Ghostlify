# Plan (DAY RUN; Overlord-approved scope, stops after T7)

Gate 1 verdict: PROCEED with conditions C1-C3 (docs/status.md). No row closes without a named test and real command or CI output. "ACCEPTED" means a fresh read-only Checker accepted it; it does NOT mean tested on a device (nothing is).

| # | Task | Size | State | Commit | Evidence pointer |
|---|---|---|---|---|---|
| T1 | Provider interface + profile table/validator (`src/GLProfile.c`, `src/GLProfile.h`, `src/GLProvider.h`, `src/GLProvider.c`, `src/GLProviderFake.c`, `tests/test_profile.c`, `Makefile.host`; table lives in GLProfile.c); cmd `make -f Makefile.host test` | M | ACCEPTED (reject_count 0) | 64fe9c9 | docs/status.md "T4 evidence" (host test counts, mutation check, T1 worker-run) |
| T2 | Missing host tests + mutation check (`tests/test_provider.c`, `test_consistency.c`, `test_failclosed.c`); same cmd | S | ACCEPTED (reject_count 0) | 64fe9c9 | docs/status.md "T4 evidence" (3 mutation checks RED then GREEN, restored byte-identical) |
| T3 | Makefile/control/libSandy plist packaging; libSandy rootless path verified in code (D-006); C2 approved; root `Ghostlify.plist` (D-007); control Depends reduced (D-008) | M | ACCEPTED after reject_count 2 (first attempt 4070ded and retry 1fd6ef4 REJECTED, task BLOCKED); Overlord approved ONE final targeted fix; fresh Checker ACCEPTED T3-final (six edits plus Decision 4) | 4070ded, 1fd6ef4, d68aed8 | docs/status.md "T3 packaging evidence" (HISTORICAL Depends text), D-006, D-007, D-008 |
| T4 | Hooking implementation: `Tweak.xm`, `src/GLCraneProvider.{h,m}`, `src/GLProcess.*`, `src/GLRouter.*`; host-tested core; device code compiled only | L | ACCEPTED (reject_count 0); NOT tested on device | ebcd277 | docs/status.md "T4 evidence"; D-009, D-010; open items N1-N3, N6 |
| T5 | On-device smoke-test checklist (`docs/smoke-test.md`), results blank until run on iPhone 8 | S | ACCEPTED (reject_count 0); 79 rows, all Result cells blank | 0742383 | docs/smoke-test.md; blocker C1 (no writer for Crane container keys) |
| T6 | Reconcile plan/status/architecture/requirements/decisions with reality (docs only) | S | written, awaiting Checker | not committed at time of writing | this change set |
| T7 | Phase 2 UI spec `docs/ui-spec.md` (spec only, no code) | S | written, awaiting Checker | not committed at time of writing | docs/ui-spec.md |

Pushes: 2 of 4 used. origin has commits up to 4070ded. Later commits are LOCAL; one batched push is planned at T7 (1 push reserve).

Open gates and decisions needed (Overlord):
- Section C blocker (smoke-test.md C1): choose a writer for `ghostlify.machine` / `ghostlify.osVersion`, and verify Crane persists unknown container keys (D-009). Behaviour tests cannot run before this.
- D-003: vendoring `libCrane.h` into git is NOT approved; local-only under $THEOS is approved (C1). C2 (toolchain apt installs and ldid build) is approved and done.
- Package IDs `com.opa334.crane`, `com.opa334.libsandy`, `ellekit` are UNVERIFIED (smoke-test.md section A); decide whether to add any to `control` Depends afterwards.
- arm64e: built with an ABI warning, NOT testable on iPhone 8; accept the risk or drop the slice.
- Non-blocking T4 Checker items N1-N3, N6 (docs/architecture.md "Open items").

## Phase 2 backlog
See docs/ui-spec.md (T7, written, awaiting Checker). Spec only; nothing implemented; no item below is approved for Phase 1. Each bullet is a section heading of the spec and a Phase 2 candidate, subject to Overlord promotion:
- Scope and constraints (C3, validators, storage open question)
- Home Screen
- App Picker (C3 tension: pick app -> pick its Crane container)
- Configuration Overview
- Device Model card (RAM/CPU/Storage need a spoof-surface decision)
- Battery, Screen, Network, Cellular, Locale, TimeZone, Other, Advanced privacy controls, Misc (Network, Advanced privacy controls and Duplicate Contents need Overlord privacy review first)
- Delivery options (PreferenceLoader vs companion app, proposal only)
- Open questions for the Overlord
