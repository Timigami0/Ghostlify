# Ghostlify on-device smoke test (T5)

Status: PARTIALLY RUN (only the rows with a filled Result cell and the "Device results (iPhone 8)" section below; all inputs Overlord-reported on device, not independently verified by Claude). Every other row has no recorded result (the package was installed, Overlord-reported, but no install output was provided). Tx hashes: none, UI only (no chain).

Target (Overlord-stated, NOT verified by any agent): iPhone 8 (arm64), iOS 16.7.15, Dopamine 3.0.13 rootless. Package under test: `packages/com.timigami.ghostlify_0.0.1_iphoneos-arm64.deb` (name as built in docs/status.md T3 evidence; confirm that the file you install is the one from the current build).

Rules for this document:
- Every Result cell is blank until a human runs the step on the device (exception: the C3-C5, C7, C8, C10 cells filled from Overlord-reported iPhone 8 results). Write PASS or FAIL (or PARTIAL PASS with what is missing) plus the pasted evidence. Never fill a cell from memory or from code reading.
- Everything under "Expected" is derived from the code or docs in this repo (cited in Notes where possible), not from observed device behavior. Treat all of it as a hypothesis.
- Do not spoof or test anything outside Phase 1 scope (see docs/ui-spec.md, section Excluded). Phase 1 covers only containers chosen in Crane (C3).
- Log prefix (verified by grep in `Tweak.xm` and `src/GLCraneProvider.m`): every Ghostlify log line is `ghostlify event=<code>`. Codes in code: `skip` (os_log_debug, so NOT persisted at default level), `passthrough`, `active`, `mg_symbol_missing` (Tweak.xm); `sandy_unavailable`, `sandy_apply_failed`, `no_bundle_id`, `crane_unavailable`, `crane_exception`, `profile_invalid`, `store_unreadable`, `store_invalid` (GLCraneProvider.m; the two `store_*` codes are the Ghostlify plist read failures, D-012). No bundle id, container id or profile value should ever appear in a Ghostlify log line (D-010); a leak of any of them is a FAIL.
- No os_log subsystem or category is defined by Ghostlify (calls use `OS_LOG_DEFAULT`), so filter by message text, not by subsystem.

Table columns: ID | Step | Expected | Command/evidence to paste | Result | Notes

## A. Package ID verification in Sileo

`control` Depends was reduced to `firmware (>= 15.0)` per Decision 4 / D-008 because these IDs are unverified. The Overlord decides after this section whether to add any of them to Depends.

| ID | Step | Expected | Command/evidence to paste | Result | Notes |
|---|---|---|---|---|---|
| A1 | In Sileo, open the Crane package page (from Havoc) and read its package identifier | `com.opa334.crane` (expected, UNVERIFIED) | Screenshot of the package detail, plus `dpkg -l \| grep -i crane` |  | Record the actual ID, version and source repo. Full Crane, not Crane Lite (CLAUDE.md). |
| A2 | In Sileo, open the libSandy package page and read its package identifier | `com.opa334.libsandy` (expected, UNVERIFIED) | Screenshot, plus `dpkg -l \| grep -i sandy` |  | The D-002 license audit records libSandy source rev 9c77311... as control Version 1.1.6-4; compare to installed version. |
| A3 | In Sileo or via dpkg, find the ElleKit package identifier | `ellekit` (expected, UNVERIFIED) | `dpkg -l \| grep -i ellekit` |  | Whether ElleKit is the injection provider on this Dopamine install is also unverified (see F4). |
| A4 | Record installed versions of all three | n/a (record only) | `dpkg -l` lines for the three packages |  | No expected value exists; nothing is pinned in `control`. |
| A5 | Record whether the Overlord adds Depends entries | n/a (decision) | Overlord note |  | Do not edit `control` from this checklist. |

## B. Install

| ID | Step | Expected | Command/evidence to paste | Result | Notes |
|---|---|---|---|---|---|
| B1 | Install `com.timigami.ghostlify_0.0.1_iphoneos-arm64.deb` via Sileo or `dpkg -i` | Install completes with no dpkg error | Full dpkg or Sileo output |  | Rootless scheme: files land under `/var/jb` (D-006). |
| B2 | Confirm package registered | `com.timigami.ghostlify` 0.0.1 listed | `dpkg -l com.timigami.ghostlify` |  | From `control`. |
| B3 | Confirm tweak files exist | `Ghostlify.dylib` and `Ghostlify.plist` present | `ls -l /var/jb/Library/MobileSubstrate/DynamicLibraries/Ghostlify.dylib /var/jb/Library/MobileSubstrate/DynamicLibraries/Ghostlify.plist` |  | docs/architecture.md "Packaging". |
| B4 | Confirm filter plist content | Filter -> Bundles contains `com.apple.UIKit` | `cat /var/jb/Library/MobileSubstrate/DynamicLibraries/Ghostlify.plist` |  | D-007. |
| B5 | Confirm libSandy profile exists | File present at `/var/jb/Library/libSandy/Ghostlify.plist` | `ls -l /var/jb/Library/libSandy/Ghostlify.plist` |  | D-006: sandyd reads `<jbroot>/Library/libSandy/<name>.plist`. |
| B6 | Confirm libSandy profile ownership | uid 0 and gid 0 | `ls -ln /var/jb/Library/libSandy/Ghostlify.plist` |  | sandyd returns no extensions if not 0/0 (D-006, sandyd/main.m:139-143). If not 0/0, record it and treat as a packaging bug. |
| B7 | Confirm libSandy profile content | AllowedProcesses `*`; TWO extensions: (1) mach for `com.opa334.cranehelperd.xpc`, class `com.apple.app-sandbox.mach`; (2) file, class `com.apple.app-sandbox.read`, path `/var/jb/var/mobile/Library/Preferences/com.timigami.ghostlify.plist` | `cat /var/jb/Library/libSandy/Ghostlify.plist` |  | Matches `layout/Library/libSandy/Ghostlify.plist` (second extension added by D-012; the older one-extension expectation is historical). |
| B8 | Check linked install-names of the tweak dylib | `@rpath/libsandy.dylib`, `@rpath/libcrane.dylib`, `@rpath/CydiaSubstrate.framework/CydiaSubstrate` | `otool -L /var/jb/Library/MobileSubstrate/DynamicLibraries/Ghostlify.dylib` (or run on a host after `dpkg-deb -x`) |  | docs/architecture.md lines 36 and 59. otool/ldid availability on device is UNVERIFIED. |
| B9 | Check rpath entries | rpath includes `/var/jb/usr/lib` | `otool -l <dylib> \| grep -A2 LC_RPATH` |  | D-006 last row. |
| B10 | Locate the libraries that the rpath must resolve | `libsandy.dylib`, `libcrane.dylib`, and `CydiaSubstrate.framework/CydiaSubstrate` exist under a resolvable rpath directory | `find /var/jb -name 'libsandy*' -o -name 'libcrane*' -o -name 'CydiaSubstrate*'` |  | Actual locations are UNVERIFIED; any of the three missing means the tweak dylib fails to load (passthrough by construction, docs/architecture.md line 59). |
| B11 | Userspace reboot | Device returns to SpringBoard normally | Note time and whether respring or boot loop occurred |  | Method: Dopamine userspace reboot; record exact steps used. |
| B12 | After reboot, confirm packages still installed and files present | Same results as B2, B3, B5 | Repeat B2, B3, B5 commands |  |  |
| B13 | Check for `.deb` signing or ldid issues surfaced at install | None | Any dpkg/Sileo warnings |  | No install warnings or output were reported; tweak dylib signature acceptance inside apps is NOT tested (docs/architecture.md). |
| B14 | Confirm the debug CLI is installed and executable | `/var/jb/usr/bin/ghostlifyctl` present, mode executable, owner 0/root | `ls -ln /var/jb/usr/bin/ghostlifyctl` |  | The copy-build .deb listed it (169552 bytes, 0/root, `dpkg-deb -c`, orchestrator-run). The CLI ran on the device (Overlord-reported); this row's `ls` check (path, mode, owner) has no recorded result. D-012. |

## C. Phase 1 writer: `ghostlifyctl` and the Ghostlify plist (D-012)

Section C used to be a blocker (no writer). Per D-012 (Overlord Decision 1) the Phase 1 writer is the debug CLI `ghostlifyctl` (installed at `/var/jb/usr/bin/ghostlifyctl`), which manages a Ghostlify-owned plist at `/var/jb/var/mobile/Library/Preferences/com.timigami.ghostlify.plist` and also probes whether Crane persists unknown container keys. The provider reads Crane keys first, then this plist (src/GLCraneProvider.m). Only C3-C5, C7, C8 and C10 have Result cells (Overlord-reported on device, see Device results); every other Result cell is blank. Exit codes (tools/ghostlifyctl/main.m): 0 ok, 1 usage, 2 refused/invalid input, 3 runtime failure. Output is plain `key=value` on stdout; diagnostics (`error=<code>`) on stderr. Which user should run the CLI (root or mobile) and whether it needs entitlements is UNVERIFIED: the built CLI carries none; if `crane_manager=unavailable`, record it and do not guess entitlements.

WARNING for C4: `probe --app <bundleId> --write-test` TEMPORARILY MODIFIES Crane container settings of that app's active container (adds the key `ghostlify.probe`, then restores the original dictionary and verifies the restore). Run it only on a container you can afford to repair by hand; record `restore=` exactly.

| ID | Step | Expected | Command/evidence to paste | Result | Notes |
|---|---|---|---|---|---|
| C1 | Run the CLI with no arguments | Usage text on stderr, exit 1 | `ghostlifyctl; echo "exit=$?"` |  | Also records which user ran it (`id`). Run-as user and entitlements UNVERIFIED (D-012). |
| C2 | `ghostlifyctl probe` (read-only) | `store_path=...`, `store_state=missing` (first run) or `ok`/`unreadable`/`invalid`, `crane_manager=available`; with Crane: `crane_apps_with_nondefault_containers=<n>`; exit 0. `crane_manager=unavailable` exits 3. | Full stdout and `echo "exit=$?"` |  | If `unavailable` or empty, record it; this is the first test of libCrane XPC access from an unsandboxed process. |
| C3 | `ghostlifyctl probe --app <bundleId>` for the test app (C13) | `app_supported_by_crane=yes`, `app_container_count=<n>`, `active_container=<id>`; exit 0. Check the id against the store charset (N7): it must match `[A-Za-z0-9._-]{1,128}`. | Stdout; the id checked with `echo "<id>" \| grep -E '^[A-Za-z0-9._-]{1,128}$'` | PARTIAL PASS (Overlord-reported on device, not independently verified by Claude; iPhone 8, `probe --app com.opera.OperaTouch` -> `active_container=DEFAULT`; other fields and exit code not reported) | An id outside the charset cannot be stored: `set ... --active` exits 2 (`active_container_id_unstorable`) and the tweak silently stays passthrough. The real Crane id format is UNKNOWN. |
| C4 | `ghostlifyctl probe --app <bundleId> --write-test` (WARNING above) | `write_test=PERSISTED`, `NOT_PERSISTED` or `ERROR`, and `restore=ok`; exit 0 unless `ERROR` or `restore=FAILED` (exit 3). Refuses (exit 3) if the original settings are not a dictionary. | Full stdout and stderr, exit code; then re-run `probe --app <bundleId>` and confirm the container is unchanged in Crane | PARTIAL PASS (output fields match; exit code not reported; re-probe not reported) (Overlord-reported on device, not independently verified by Claude; iPhone 8, `probe --write-test` -> `write_test=PERSISTED`, `restore=ok`; exit code and the follow-up re-probe not reported) | This is the answer to D-009 (does Crane persist unknown keys): PERSISTED is only what the Crane daemon returns on read-back, not proof of on-disk persistence (N10; re-read after a respring is not defined here). A SIGINT during the test skips the restore (N5). |
| C5 | Set a VALID pair: `ghostlifyctl set <bundleId> --active iPhone14,2 16.0` (a pair from the table in `src/GLProfile.c`; record the pair actually used) | stdout `result=set`, exit 0 | Stdout and exit code | PARTIAL PASS (output fields match; exit code not reported) (Overlord-reported on device, not independently verified by Claude; iPhone 8, `set com.opera.OperaTouch --active iPhone14,2 16.5` -> `result=set`; pair used iPhone14,2 / 16.5; exit code and explicit `<containerId>` form not reported) | The pair table is "from model knowledge, NOT verified" (GLProfile.c:1-4). Also try an explicit `<containerId>` form once with the id printed by C3. |
| C6 | Set an INVALID pair: `ghostlifyctl set <bundleId> --active iPhone10,3 17.0` (outside the row's range, see D16) | Nothing written; stderr `error=tuple_or_store_file_invalid`, exit 2 | Stderr and exit code; then `ghostlifyctl list` shows no new entry |  | Also record one bad-id refusal, e.g. a container id containing `\|` (expect exit 2, `container_id_invalid`). |
| C7 | `ghostlifyctl get <bundleId> --active` | After C5: `found=yes`, `machine=iPhone14,2`, `marketing=...`, `model=...`, `os_version=16.0.0` (printed with three components), exit 0. Unknown entry: `found=no`, exit 0. | Stdout and exit code | PARTIAL PASS (output fields match; exit code not reported) (Overlord-reported on device, not independently verified by Claude; iPhone 8, `get` -> `found=yes`, `machine=iPhone14,2`, `marketing=iPhone 13 Pro`, `model=D63AP`, `os_version=16.5.0`; matches the pair set in C5, 16.5 instead of 16.0; exit code not reported; table values still NOT verified against real devices) | `model` and `marketing` come from the table in `src/GLProfile.c`, NOT verified against real devices (F7). |
| C8 | `ghostlifyctl list` | `entries=<n>` then `entry=<bundleId>\|<containerId>` lines; no file: `entries=0`, exit 0 | Stdout | PARTIAL PASS (output fields match; exit code not reported) (Overlord-reported on device, not independently verified by Claude; iPhone 8, `list` -> `entries=1` with `com.opera.OperaTouch\|DEFAULT`; exit code not reported) | Do not paste real bundle ids into public places if that matters to you; this file is local. |
| C9 | `ghostlifyctl clear <bundleId> --active` | `result=cleared` (entry removed), exit 0; `result=absent` when there is no such entry (store file missing, or file present without that entry; main.m prints it for any miss) | Stdout, then `ghostlifyctl get` -> `found=no` |  | Record which of the two cases applied. Re-run C5 afterwards so D-F have a configured container. |
| C10 | Plist exists after a `set` | File present at `/var/jb/var/mobile/Library/Preferences/com.timigami.ghostlify.plist` | `ls -l /var/jb/var/mobile/Library/Preferences/com.timigami.ghostlify.plist` | PARTIAL PASS (ls output not provided; size/owner Overlord-reported) (Overlord-reported on device, not independently verified by Claude; iPhone 8, file `/var/jb/var/mobile/Library/Preferences/com.timigami.ghostlify.plist` created, 430 bytes, owner mobile:mobile; pasted `ls` output not provided) | `GLStorePlistPath()` resolves the jbroot at runtime (libroot), so the printed `store_path=` in C2 is the authoritative path. |
| C11 | Plist ownership and mode | Mode `0644` (`-rw-r--r--`); owner is whichever user ran the CLI (UNVERIFIED which user is right for the sandboxed readers) | `ls -ln /var/jb/var/mobile/Library/Preferences/com.timigami.ghostlify.plist` |  | Writer sets `fchmod 0644` then renames from a temp file in the same directory (D-012). The reader has no owner check (N9). |
| C12 | Preferences directory exists (UNVERIFIED) | `/var/jb/var/mobile/Library/Preferences` exists and is writable by the CLI's user | `ls -ld /var/jb/var/mobile/Library/Preferences` |  | The writer never creates directories; if missing, `set` fails with `error=store_io` and exit 3 (the `errno=` value). |
| C13 | Sandboxed app reads the plist: with C5 set for the test app's active container, relaunch the app (container A) and watch the log | `ghostlify event=active` (profile resolved from the plist). `ghostlify event=store_unreadable` => file unreadable, likely sandbox/extension (C14). `ghostlify event=store_invalid` => file or tuple rejected. Plain `passthrough` => entry not found or id not storable (indistinguishable in the log). | Console lines filtered on `ghostlify event=` (see H3) |  | Codes at src/GLCraneProvider.m:59 and :62. Needs a test app that displays the values (C15). The libSandy Success result no longer proves the mach grant when only the file token is issued (N6). |
| C14 | libSandy file extension on the `/var/jb` symlink path (UNVERIFIED) | Sandboxed app can read the plist (C13 shows `active`, not `store_unreadable`) | C13 outcome; if `store_unreadable`, record `sandbox_extension` behavior observed by any method you can define |  | D-012 item 3: `sandbox_extension_issue_file` may not accept or honor the `/var/jb/...` symlink path; also not known whether it can be issued before the file exists. Do not guess a fix; record the observation. |
| C15 | Identify the test app used for D-E (prints or logs the 5 API outputs). | A named app or helper that shows the values | App name, bundle id, how it displays values |  | No such app exists in this repo. Do not log values from the Ghostlify tweak itself (D-010 forbids it). |

## D. Behaviour (requires C)

Setup: configure container A with `ghostlifyctl set` (C5) using a valid table pair from `src/GLProfile.c` (the table itself is "from model knowledge, NOT verified", GLProfile.c:1-4). Suggested pairs, record the pair actually used:
- Pair 1: `ghostlify.machine` = `iPhone14,2` (iPhone 13 Pro, model `D63AP`), `ghostlify.osVersion` = `16.0` (allowed range 15-18 for that row).
- Pair 2 (patch formatting): `iPhone15,2` (iPhone 14 Pro, model `D73AP`), `16.4.1`.
Container B stays unconfigured. First record the REAL values of the device in container B (baseline) for every row below.

| ID | Step | Expected | Command/evidence to paste | Result | Notes |
|---|---|---|---|---|---|
| D0 | Record which pair is set in container A, and baseline real values of the device | n/a (record) | Pair used; real `ProductType`, `HWModelStr`, `ProductVersion` from container B |  | Real values are device facts, not asserted here. |
| D1 | Container A: `MGCopyAnswer(ProductType)` | Spoofed machine string (Pair 1: `iPhone14,2`) | Test app output |  | Router: GLRouter.c lookup key `ProductType`. |
| D2 | Container A: `MGCopyAnswer(HWModelStr)` | Spoofed model (Pair 1: `D63AP`) | Test app output |  |  |
| D3 | Container A: `MGCopyAnswer(ProductVersion)` | Spoofed version (Pair 1: `16.0`) | Test app output |  | Patch 0 is formatted without patch component (`16.0`); Pair 2 gives `16.4.1` (GLRouter.c:5-14). |
| D4 | Container A: `uname()` `machine` field | Spoofed machine | Test app output |  | Only `machine` is rewritten. |
| D5 | Container A: `sysctlbyname("hw.machine")` | Spoofed machine | Test app output |  |  |
| D6 | Container A: `sysctlbyname("hw.model")` | Spoofed model | Test app output |  |  |
| D7 | Container A: `sysctlbyname("kern.osproductversion")` | Spoofed version | Test app output |  |  |
| D8 | Container A: sysctlbyname with a too-small buffer (e.g. 4 bytes) on `hw.machine` | returns -1, errno ENOMEM, buffer unchanged | Return value, errno, `*oldlenp` |  | Tweak.xm:82; real sysctl would copy a partial result. Deliberate deviation. |
| D9 | Container A: sysctlbyname with `oldp == NULL` (size query) | returns 0 and length of spoofed string + 1 | Return value and length |  | GLRouter.c:49. |
| D10 | Container A: `-[UIDevice systemVersion]` | Spoofed version string | Test app output |  |  |
| D11 | Container A: `-[NSProcessInfo operatingSystemVersion]` | major/minor/patch of the spoofed version (Pair 1: 16/0/0) | Test app output |  |  |
| D12 | Container A: `isOperatingSystemAtLeastVersion` boundary checks against Pair 1 (16.0.0) | (15,9,9) YES; (16,0,0) YES; (16,0,1) NO; (16,1,0) NO; (17,0,0) NO | Result for each of the five calls |  | The real device is 16.7.15, so (16,0,1) and (16,1,0) distinguish spoofed from real (real would say YES). |
| D13 | Container A: consistency check across all 5 APIs | machine, model, marketing class and OS version never contradict each other between APIs | Table of all values side by side |  | Marketing name is not exposed through these 5 APIs; compare machine and model only. |
| D14 | Switch the app to container B (unconfigured) in Crane and relaunch | All 5 APIs return real values (same as D0 baseline) | Test app output |  | Passthrough: GL_PROVIDER_NONE (D-009). Log should show `ghostlify event=passthrough`. |
| D15 | Switch back to container A | Spoofed values again | Test app output |  | Hooks are decided once per process (D-010): relaunch the app after each switch. Record whether a relaunch was required. |
| D16 | Invalid pair in a container (e.g. machine and OS outside table range) | Passthrough, `ghostlify event=profile_invalid` | Console line plus test app output |  | `gl_profile_make` returns an error; this also needs the writer from C. Pick a pair outside the table, e.g. `iPhone10,3` with `17.0` (out of that row's range 11-16). |

Known leaks (expected to STILL show real values; record what is observed, a leak is expected, not a FAIL):

| ID | Step | Expected | Command/evidence to paste | Result | Notes |
|---|---|---|---|---|---|
| D20 | Container A: `uname()` `release` and `version` | Real (leaks) | Test app output |  | docs/architecture.md Known leaks. Gap ACCEPTED for Phase 1 (D-013); backfill is Phase 1.5 (docs/plan.md). |
| D21 | Container A: `sysctlbyname("kern.osversion")`, `kern.osrelease`, `kern.version` | Real (leaks) | Test app output |  | Same: D-013. |
| D22 | Container A: `-[NSProcessInfo operatingSystemVersionString]` | Real (leaks) | Test app output |  | Will contradict D11 if it leaks. D-013. |
| D23 | Container A: `sysctl()` by MIB (not by name) for hw.machine | Real (leaks) | Test app output |  |  |
| D24 | Container A: raw syscall for sysctl or uname | Real (leaks) | Test app output |  |  |
| D25 | Container A: screen bounds and scale | Real iPhone 8 values (leaks) | Test app output |  |  |
| D26 | Container A: `-[UIDevice model]` and `-[UIDevice name]` | Real (not hooked) | Test app output |  | Not in the hook list (Tweak.xm). |
| D27 | Container A: other MGCopyAnswer keys (serial number, UDID, etc.) | Real (pass through) | Test app output |  | Only ProductType, HWModelStr, ProductVersion are routed. |
| D28 | Container A: read `/System/Library/CoreServices/SystemVersion.plist` from the app, if the sandbox permits | Real (leaks) | Test app output |  | Path is the standard iOS location; UNVERIFIED that the app sandbox allows the read. |

## E. Safety and passthrough

| ID | Step | Expected | Command/evidence to paste | Result | Notes |
|---|---|---|---|---|---|
| E1 | Respring and use SpringBoard normally with Ghostlify installed | SpringBoard unaffected; respring OK | Note result |  | D-010: `com.apple.springboard` is skipped, no hook. |
| E2 | Console log for SpringBoard-related lines | No Ghostlify line, or only `ghostlify event=skip` (debug level, so likely invisible by default) | Console output filtered on `ghostlify event=` |  | See H for how to capture; `skip` needs debug-level capture. |
| E3 | Launch an app extension (e.g. a share sheet or widget from a third-party app) | Extension untouched (no hook installed) | Observed behavior and log lines |  | Extensions are rejected by the `.app` suffix check (GLProcess.c per D-010). |
| E4 | Launch a `com.apple.*` system app (e.g. Safari, Settings) while container selection exists | Untouched; no spoofed values, no crash | Observed values from a trusted source, log lines |  | Deliberate Phase 1 behavior (D-010). Needs an app that can display values; otherwise record only "no crash". |
| E5 | Check that no non-app daemon crashes after install | No new crash logs for daemons | `ls -lt /var/mobile/Library/Logs/CrashReporter` |  | Filter plist loads in every UIKit process (D-007). |
| E6 | Passthrough with Crane absent: temporarily remove Crane (record exact command) and launch the test app | App launches normally; real values | Command used, observed behavior |  | Likely path: tweak dylib fails to load because `@rpath/libcrane.dylib` is missing (architecture.md:59), so no `ghostlify event=` line at all. This tests load failure, not `crane_unavailable`. |
| E7 | Passthrough with libSandy missing: temporarily remove or disable libSandy (record exact command) and launch the test app | App launches normally; real values | Command used, observed behavior |  | Same caveat: removing the dylib triggers load failure, not `sandy_unavailable`. Restore afterwards and record that restore succeeded. |
| E8 | Passthrough with the libSandy profile missing or not 0/0 owned (restore afterwards) | App launches normally; real values; likely `sandy_apply_failed` | Console line and test app output |  | The exact error code sandyd returns is UNVERIFIED. |
| E9 | Sandboxed third-party app: libSandy grant works | `ghostlify event=active` logged (when container configured), proving Crane XPC reachable | Console line `ghostlify event=active` |  | Order in code: libSandy_works, libSandy_applyProfile, then CraneManager (D-009). |
| E10 | Observe the unhappy path wording `sandy_unavailable` when libSandy reports not working | `ghostlify event=sandy_unavailable` | Console line |  | There may be no easy way to force this on the device; mark N/A if not reproducible and say why. |
| E11 | 5 cold launches of the test app in container A, record duration in ms | Added launch delay bounded: max 500 ms from the Ghostlify resolve wait (D-010) | Five numbers in ms and how measured (e.g. screen recording frame count) |  | Compare against 5 cold launches with Ghostlify removed or in unconfigured container B. The 500 ms bound is a code constant (`GL_RESOLVE_TIMEOUT_MS`, Tweak.xm:21); actual cost is unmeasured. |
| E12 | Timeout case: if any launch exceeds the bound, check log | `ghostlify event=passthrough` and real values for that process lifetime | Console line, test app output |  | Timeout and "container not configured" both log only `passthrough`; they cannot be told apart from the log. |
| E13 | Log contents scan | No bundle id, container id, profile value or other PII in any `ghostlify event=` line | Console output covering all of D-E |  | D-010. |
| E14 | Crash log scan after all tests | No Ghostlify-related crash logs | `ls -lt /var/mobile/Library/Logs/CrashReporter` and grep for `Ghostlify` in new files |  | Directory path is the standard iOS location; UNVERIFIED that it is readable on this setup. |

## F. Review follow-ups to verify on device (from Checker, all UNVERIFIED)

| ID | Step | Expected | Command/evidence to paste | Result | Notes |
|---|---|---|---|---|---|
| F1 | MGCopyAnswer arity: determine whether `MGCopyAnswer` on iOS 16.7 reads a second argument (a `CFDictionaryRef` options parameter) | Unknown. The hook already forwards a second pointer-sized options argument (D-011), so x1 is preserved either way. | Disassembly of the symbol, or observation of a call with options |  | Tweak.xm:87-101 declares `void *options` and forwards it per D-011; whether the real symbol reads it is UNVERIFIED on iOS 16.7; runtime behaviour NOT tested (arm64 disassembly of the hook was worker-run; arm64e not disassembled). |
| F2 | MGCopyAnswer hookability on iOS 16: is the symbol found by `dlsym(libMobileGestalt, "MGCopyAnswer")`, and do internal callers bypass it (e.g. via `MGCopyAnswer_internal`)? | Symbol found; no `ghostlify event=mg_symbol_missing`. Internal-caller bypass unknown. | Console grep for `mg_symbol_missing`; D1-D3 results |  | architecture.md:70. |
| F3 | Late result after timeout (N2): if `libSandy_applyProfile` completes after the 500 ms wait, does it still grant the mach extension while the process stays passthrough? | Unknown. Code lets the worker continue after abandonment but installs no hooks. | Method NOT defined here; record how it was observed |  | Could mean a granted extension with no spoofing. The Overlord or Checker must define an observation method; do not mark tested without one. |
| F4 | ElleKit loads the filter `com.apple.UIKit` | Tweak dylib loads into UIKit apps (observable by `ghostlify event=` lines in an injected app) | Console lines, plus E-section results |  | D-007 and D-006 open items: ElleKit loading from `/var/jb/Library/MobileSubstrate/DynamicLibraries` is from memory. |
| F5 | CydiaSubstrate provider on Dopamine for `MSHookFunction` | `@rpath/CydiaSubstrate.framework/CydiaSubstrate` resolves; hooks apply | B8, B10 output; D4-D7 results |  | architecture.md:59: provider on Dopamine unverified. |
| F6 | libsandy.tbd symbol completeness vs the real libsandy dylib | `libSandy_applyProfile` and `libSandy_works` resolve at load | dyld load success (any `ghostlify event=` line), `nm -gU` of the real libsandy dylib |  | The tbd was hand-written (architecture.md:37). |
| F7 | Model-table values in `src/GLProfile.c` match real devices (model strings such as `D63AP`, machine ids) | Unknown | D1-D2 output vs an independent source for the chosen pair |  | Table is "from model knowledge, NOT verified" (GLProfile.c:1-4). |

## G. arm64e

| ID | Step | Expected | Command/evidence to paste | Result | Notes |
|---|---|---|---|---|---|
| G1 | arm64e slice | NOT testable on iPhone 8 (arm64). Built only. | n/a |  | Linker warns "was built with an incompatible arm64e ABI compiler" (clang 11.1.0, docs/architecture.md:52). Cause not verified. |
| G2 | Decision | Needs an arm64e device, or the Overlord explicitly accepts the risk | Overlord note |  | The slice may be unusable on iOS 16 arm64e devices. |

## H. Evidence to collect

Paste the following output into the Command/evidence cells above. Availability of each tool on the Dopamine device is UNVERIFIED.

| ID | Step | Expected | Command/evidence to paste | Result | Notes |
|---|---|---|---|---|---|
| H1 | Package state | n/a (record) | `dpkg -l \| grep -i -E 'ghostlify\|crane\|sandy\|ellekit'` |  |  |
| H2 | File ownership | n/a (record) | `ls -ln /var/jb/Library/libSandy/Ghostlify.plist /var/jb/Library/MobileSubstrate/DynamicLibraries/Ghostlify.dylib /var/jb/Library/MobileSubstrate/DynamicLibraries/Ghostlify.plist` |  |  |
| H3 | Ghostlify log lines | Lines starting with `ghostlify event=` only | Console (on-device or from a Mac over USB) with a text filter on `ghostlify event=`; enable debug-level messages to see `skip` |  | Exact prefix verified in Tweak.xm:147,152,158 and GLCraneProvider.m:14. Which Console or `log` tool works on this device is UNVERIFIED. |
| H4 | Crash logs | n/a (record) | `ls -lt /var/mobile/Library/Logs/CrashReporter` |  |  |
| H5 | Linked libraries | n/a (record) | `otool -L` and `otool -l \| grep -A2 LC_RPATH` on the installed dylib |  |  |
| H6 | Device facts | n/a (record) | `uname -a`, Settings > General > About screenshot, Dopamine version screen |  | Overlord states iOS 16.7.15 and Dopamine 3.0.13; record what the device actually reports. |

## Device results (iPhone 8)

Source: Overlord-reported on device, not independently verified by Claude. No raw console output, exit codes or screenshots were provided; fragments below are as reported. Device: iPhone 8, iOS 16.7.15, Dopamine 3.0.13 rootless, ElleKit 1.2. Installed: com.timigami.ghostlify 0.0.1, libSandy 1.1.6-4 (com.opa334.libsandy), full Crane 1.3.18-2.

Checked (reported):
- C3: `ghostlifyctl probe --app com.opera.OperaTouch` -> `active_container=DEFAULT` (matches the id charset).
- C4: `probe --write-test` -> `write_test=PERSISTED`, `restore=ok`. PERSISTED is the Crane daemon read-back only (N10), not proof of on-disk persistence.
- C5, C7, C8: `set com.opera.OperaTouch --active iPhone14,2 16.5` -> `result=set`; `get` -> `found=yes`, `machine=iPhone14,2`, `marketing=iPhone 13 Pro`, `model=D63AP`, `os_version=16.5.0`; `list` -> `entries=1` (`com.opera.OperaTouch|DEFAULT`).
- C10 (and implicitly C12): plist `/var/jb/var/mobile/Library/Preferences/com.timigami.ghostlify.plist` created, 430 bytes, mobile:mobile. The mode (C11) was not reported, so C11 stays blank.
- Opera (`com.opera.OperaTouch`) launched cleanly on Crane containers 01 (Default) and 02 with no Safe Mode alert. No matching row exists (closest: E9, which needs `ghostlify event=active` log evidence that was not reported), so E9 stays blank.
- Installed package versions as listed above (A4/H1 record-only rows left blank: no pasted `dpkg -l` output).

NOT tested (after this device run):
- Container 02 spoof verification: that the profile actually applied inside the app on container 02 (UIDevice/MG/uname/sysctl values), and D1-D16 generally.
- Sandboxed AppStore-process `store_unreadable` (C13/C14): whether a sandboxed process can read the plist through the libSandy file extension on the `/var/jb` path.
- libSandy plist path receipt in sandboxed processes.
- Sileo package IDs for Crane and ElleKit (section A); rows A1-A3 left blank.
- arm64e runtime; kernel/build string spoofing (D20-D22 known leaks, D-013/D-015).
- C1, C2, C6, C9, C11, the E and F sections, and everything else not listed under Checked.

## NOT tested (summary)

Apart from the "Device results (iPhone 8)" section above (Overlord-reported, not independently verified by Claude), everything in this document is NOT tested. In particular:
- Userspace reboot behavior, install output, and where `@rpath` dependencies actually resolve inside apps (the tweak was installed, Overlord-reported).
- Sileo package IDs for Crane and ElleKit ("expected", UNVERIFIED); the libSandy ID `com.opa334.libsandy` is Overlord-reported only, and section A rows are blank.
- On-disk persistence of the `ghostlify.*` keys in Crane (D-009; C4 PERSISTED is the daemon read-back only, N10), the `ghostlifyctl` commands not in the Device results section (C1, C2, C6, C9), plist mode and directory checks (C11, C12), the sandboxed plist read and the libSandy file extension on the `/var/jb` symlink path (C13-C14), and the CLI's run-as user and entitlements.
- `MGCopyAnswer` second-argument use by the real symbol on iOS 16.7 (F1), and the arm64e slice of that hook (not disassembled).
- The 5 spoofed APIs end to end, passthrough in unconfigured containers, and consistency.
- Known leaks (uname release/version, kern.osversion/osrelease/version, operatingSystemVersionString, MIB sysctl, raw syscalls, screen bounds, UIDevice model/name, other MG keys).
- libSandy grant in sandboxed apps, sandy failure paths, libsandy.tbd symbol completeness.
- MGCopyAnswer arity, hookability and internal-caller bypass on iOS 16.
- Launch-time cost of the 500 ms bounded wait, and the late-result-after-timeout case.
- ElleKit/CydiaSubstrate loading with the `com.apple.UIKit` filter.
- Model-table values in `src/GLProfile.c`.
- arm64e (not testable on iPhone 8; build-only with a linker ABI warning).
- Tweak dylib signature acceptance inside apps (the ad-hoc signed `ghostlifyctl` ran, Overlord-reported).
