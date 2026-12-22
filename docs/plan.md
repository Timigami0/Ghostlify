# Plan (Phase 1 closeout: T8-T10 plus draft PR; Overlord-approved scope, stops after opening the draft PR)

Gate 1 verdict: PROCEED with conditions C1-C3 (docs/status.md). No row closes without a named test and real command or CI output. "ACCEPTED" means a fresh read-only Checker accepted it; it does NOT mean tested on a device (device evidence is only the partial, Overlord-reported smoke run in docs/status.md "Phase 1.5").

| # | Task | Size | State | Commit | Evidence pointer |
|---|---|---|---|---|---|
| T1 | Provider interface + profile table/validator (`src/GLProfile.c`, `src/GLProfile.h`, `src/GLProvider.h`, `src/GLProvider.c`, `src/GLProviderFake.c`, `tests/test_profile.c`, `Makefile.host`; table lives in GLProfile.c); cmd `make -f Makefile.host test` | M | ACCEPTED (reject_count 0) | 64fe9c9 | docs/status.md "T4 evidence" (host test counts, mutation check, T1 worker-run) |
| T2 | Missing host tests + mutation check (`tests/test_provider.c`, `test_consistency.c`, `test_failclosed.c`); same cmd | S | ACCEPTED (reject_count 0) | 64fe9c9 | docs/status.md "T4 evidence" (3 mutation checks RED then GREEN, restored byte-identical) |
| T3 | Makefile/control/libSandy plist packaging; libSandy rootless path verified in code (D-006); C2 approved; root `Ghostlify.plist` (D-007); control Depends reduced (D-008) | M | ACCEPTED after reject_count 2 (first attempt 4070ded and retry 1fd6ef4 REJECTED, task BLOCKED); Overlord approved ONE final targeted fix; fresh Checker ACCEPTED T3-final (six edits plus Decision 4) | 4070ded, 1fd6ef4, d68aed8 | docs/status.md "T3 packaging evidence" (HISTORICAL Depends text), D-006, D-007, D-008 |
| T4 | Hooking implementation: `Tweak.xm`, `src/GLCraneProvider.{h,m}`, `src/GLProcess.*`, `src/GLRouter.*`; host-tested core; device code compiled only | L | ACCEPTED (reject_count 0); hook behaviour inside apps NOT tested on device (package installed, Overlord-reported) | ebcd277 | docs/status.md "T4 evidence"; D-009, D-010; open items N1-N3, N6 |
| T5 | On-device smoke-test checklist (`docs/smoke-test.md`), results blank until run on iPhone 8 | S | ACCEPTED (reject_count 0); 79 rows at T5 time, all Result cells blank | 0742383 | docs/smoke-test.md; T5-time blocker C1 (no writer) superseded by D-012 |
| T6 | Reconcile plan/status/architecture/requirements/decisions with reality (docs only) | S | ACCEPTED (orchestrator baseline: T1-T7 ACCEPTED at 1267914) | see git log | docs/status.md task table |
| T7 | Phase 2 UI spec `docs/ui-spec.md` (spec only, no code) | S | ACCEPTED (reject_count 0), docs-only | see git log | docs/ui-spec.md |
| T8 | `ghostlifyctl` debug CLI + Ghostlify-owned plist store + provider plist fallback + libSandy file extension (D-012); `src/GLStore.{h,c}`, `src/GLStoreFile.{h,m}`, `tools/ghostlifyctl/`, `tests/test_store.c` | M | ACCEPTED (fresh Checker, reject_count 0); NOT tested on device as of T8; since then partly run (`probe --app`, `--write-test`, `set`, `get`, `list`; Overlord-reported); plist fallback and sandboxed reads NOT tested | single T8-T10 commit: see git log / PR (no hash at time of writing) | docs/status.md "T8 evidence": test_store 936 checks 0 failed, 3 mutation checks RED then GREEN, device build in copy OK; open items N1-N10 |
| T9 | `MGCopyAnswer` second pointer-sized argument forwarded (D-011), `Tweak.xm` | S | ACCEPTED (fresh Checker, reject_count 0); not host-testable; runtime NOT tested on iOS 16 | same commit: see git log / PR | docs/status.md "T9 evidence": Logos output and arm64 disassembly (worker-run); arm64e NOT disassembled |
| T10 | Docs reconcile for T8/T9: status, decisions (D-012, D-013), plan, requirements, architecture, smoke-test section C and rows B7, F1 | S | ACCEPTED (reject_count 1, then fresh re-check ACCEPTED) | same commit: see git log / PR | this change set |
| Draft PR | Open a DRAFT PR to main with Checked vs NOT tested and the iPhone 8 steps; never merged by agents | S | pending at Phase 1 closeout, after the final push; PR #1 since opened as a draft | n/a | PR #1, not merged |

Pushes (Phase 1, historical): 3 of 4 were used before the closeout phase (origin had up to 1267914). That phase batched T8-T10 into ONE commit and ONE push, the 4th and last of the Phase 1 budget.

Open gates and decisions needed (Overlord):
- Section C (smoke-test.md): `ghostlifyctl` (D-012) is the Phase 1 writer; run `probe`, `probe --app --write-test` and `set`/`get` on the iPhone 8 to learn whether Crane persists unknown container keys (D-009) and whether the sandboxed plist read works. Partly run on device (Overlord-reported; see status.md Phase 1.5): `set`/`get` worked and `--write-test` reported PERSISTED (daemon read-back only). Plain `probe`, on-disk persistence and the sandboxed plist read are NOT tested.
- D-003: vendoring `libCrane.h` into git is NOT approved; local-only under $THEOS is approved (C1). C2 (toolchain apt installs and ldid build) is approved and done.
- Sileo package IDs `com.opa334.crane` and `ellekit` are UNVERIFIED; `com.opa334.libsandy` is Overlord-reported as installed, not independently verified (smoke-test.md section A rows are blank); decide whether to add any to `control` Depends afterwards.
- arm64e: built with an ABI warning, NOT testable on iPhone 8; accept the risk or drop the slice.
- Non-blocking T4 Checker items N2, N3, N6 (docs/architecture.md "Open items"); T4 N1 (MGCopyAnswer arity) was addressed by T9 / D-011 in code, runtime NOT tested. Non-blocking T8 Checker items N1-N10 are listed in docs/status.md "T8 Checker open items" (note: these T8 N-numbers are a separate series from the T4 N-numbers).
- `control` Depends stays `firmware (>= 15.0)` until Sileo on the iPhone 8 confirms the three package IDs (D-008).

## Phase 1.5 backlog (P1.5-1 done; P1.5-2 done with nothing backfilled; other items open)
- Kernel/build string backfill (`uname` release/version, `kern.osversion`, `kern.osrelease`, `-[NSProcessInfo operatingSystemVersionString]`): attempted, no verified source, nothing backfilled (D-015). A later attempt needs the D-015 verification procedure; NO values are invented.
- T8 Checker N3 (`O_NONBLOCK` on the store `open()`): done in code, P1.5-1 ACCEPTED (D-014), device behaviour NOT tested.
- T8 Checker N5 (`ghostlifyctl` `errno=0` print; SIGINT during `--write-test`): done in code, P1.5-1 ACCEPTED (D-014), device behaviour NOT tested.
- T8 items N4, N6, N8, N9 remain OPEN (not resolved); N7 partially informed (id DEFAULT valid on device); N10 documented. Details in docs/status.md.

## Phase 2 backlog
See docs/ui-spec.md (T7, ACCEPTED). Spec only; nothing implemented; no item below is approved for Phase 1. Each bullet is a section heading of the spec and a Phase 2 candidate, subject to Overlord promotion:
- Scope and constraints (C3, validators, storage open question)
- Home Screen
- App Picker (C3 tension: pick app -> pick its Crane container)
- Configuration Overview
- Device Model card (RAM/CPU/Storage need a spoof-surface decision)
- Battery, Screen, Network, Cellular, Locale, TimeZone, Other, Advanced privacy controls, Misc (Network, Advanced privacy controls and Duplicate Contents need Overlord privacy review first)
- Delivery options (PreferenceLoader vs companion app, proposal only)
- Open questions for the Overlord
