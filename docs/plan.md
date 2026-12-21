# Plan (DAY RUN, proposed; awaits Overlord sign-off)

Gate 1 verdict: PROCEED with conditions C1-C3 (docs/status.md). No row closes without a named test and real command or CI output.

| # | Task | Size | Status |
|---|---|---|---|
| T1 | Provider interface + profile table/validator (`src/GLProfile.c`, `src/GLProfile.h`, `src/GLProvider.h`, `src/GLProvider.c`, `src/GLProviderFake.c`, `tests/test_profile.c`, `Makefile.host`; table lives in GLProfile.c); cmd `make -f Makefile.host test` | M | ACCEPTED (64fe9c9) |
| T2 | Missing host tests + mutation check (`tests/test_provider.c`, `test_consistency.c`, `test_failclosed.c`); same cmd | S | ACCEPTED (64fe9c9) |
| T3 | Makefile/control/libSandy plist packaging; verify rootless lookup path in libSandy code; C2 approved; BLOCKED at 4070ded (reject_count 2), retry T3-unblock in progress | M | retry |
| T4 | Hooking implementation (`Tweak.xm`, `src/GLHooks*.m`, `src/GLCraneProvider.m`); compiled-only until T5 | L | not started |
| T5 | On-device smoke-test checklist (`docs/smoke-test.md`), results blank until run on iPhone 8 | S | not started |
| T6 | Reconcile plan/status | S | not started |

Open gates: D-003 sign-off for vendoring libCrane.h only (C2 approved; toolchain installed).
