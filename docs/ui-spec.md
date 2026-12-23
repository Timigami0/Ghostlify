# Phase 2 UI spec (T7)

Status: Phase 2 spec. The UI built so far (`prefs/`) is the CARD-001 Home mode control and the CARD-005 "Shared profile" section (sections 2.4 and 3.1). Since CARD-003 the tweak reads the mode. The CARD-005 build is NOT run on a device (section 6). tx hashes: none, UI only.
Document state: T7 ACCEPTED (Checker, read-only) before the CARD-001 edits; those edits are not part of that verdict. T7 added no code, no Phase 1 change, no T4 expansion. Every API, path and entitlement below is UNVERIFIED unless a repo or Theos file is cited.

## 1. Scope and constraints
- C3 (docs/status.md) still restricts Phase 1 to chosen Crane containers: no per-app target lists, no jailbreak-detection hiding. Nothing here relaxes that.
- This UI would be the missing WRITER for `ghostlify.machine` and `ghostlify.osVersion` (D-009). Update: in Phase 1 the CLI `ghostlifyctl` (D-012) is the writer, via a Ghostlify-owned plist; this UI would replace or wrap it in Phase 2.
- Every value from the UI must pass the same fail-closed validators before being written: `gl_profile_make` / `gl_profile_validate` in `src/GLProfile.c` (consistent tuple of machine, board id, OS version; OS major range GL_SPOOF_OS_MIN 15 to GL_SPOOF_OS_MAX 18, per `src/GLProfile.h`). Invalid input => nothing is written (fail closed). The reader side stays fail-closed too (missing or non-string key => passthrough).
- Settings storage is an OPEN design question. Crane's own container-settings storage is not documented here and no Crane storage path is invented. Whether Crane persists unknown container keys is UNVERIFIED (D-009).
- A UI value that has no hook in Phase 1 does nothing until a separate, Overlord-approved backlog promotion adds a hook and tests. The UI spec itself promises no behaviour.

## 2. Screens and modules
Status for every module in 2.x: Phase 2 candidate, not in Phase 1 spoof surface unless stated. "API surface" entries are UNVERIFIED.

### 2.1 Home Screen
| Item | Detail |
|---|---|
| Fields / controls | Mode switch Local vs Global; short tutorial (first-run text); Preferred Country picker; Misc entry |
| Validation | Mode is a two-value enum; Preferred Country must come from a fixed list (no free text) |
| Read-only | Tutorial text; current mode label |
| Note | "Global" must not imply per-app targeting (see 2.2 and 2.3). Global means one shared profile for the chosen Crane containers only (section 3.1) |

### 2.2 App Picker
| Item | Detail |
|---|---|
| Controls | Tabs All / System / User; grid with checkmarks; search field |
| Validation | Search is display filtering only; selection output is a container identifier plus owning app bundle id |
| Read-only | App list and icons (read from the system, API UNVERIFIED) |

Tension with C3: a checkmark grid reads like a per-app target list, which C3 forbids. Proposed resolution: "pick app -> pick its Crane container". The picker only chooses WHICH app's Crane containers to configure; the unit that gets a profile is a Crane container the user already created in Crane, never a bare app. Apps without a Crane container show as not configurable. System-app rows would conflict with D-010 (Apple apps skipped in Phase 1): show them disabled, labelled "skipped". Needs Overlord confirmation.

### 2.3 Configuration Overview
| Item | Detail |
|---|---|
| Layout | 3-tab bottom bar: Spoofer, Advanced, Misc |
| Controls | Master Enable toggle; dropdown "Global: Choose" vs "Per-App Crane Containers"; actions Formulate, Generate, Apply; 3x3 module grid (entries 2.4 to 2.13) |
| Action semantics (proposed) | Formulate = assemble a candidate profile from selections; Generate = run the validators and show the resolved tuple; Apply = write validated values and show a toast confirmation. Apply is disabled while any validator fails |
| Validation | Apply requires a container selected and a validated tuple; toast text states what was written, never claims the app is spoofed (not testable from the UI) |
| Read-only | Resolved tuple preview after Generate |
| Note | "Global: Choose" must still resolve to chosen Crane containers (C3), not to all apps (rule in section 3.1) |

### 2.4 Device Model card
| Item | Detail |
|---|---|
| Controls | Custom name text field; model selector (iPhone X to iPhone 15 Pro Max) fed from `gl_devices[]` in `src/GLProfile.c`; OS Version chip (restricted by the table's per-device min/max iOS) |
| Read-only | Marketing name, hw.machine, board id (hw.model) from the table; RAM, CPU, Storage chips |
| Validation | Selector offers only table rows; OS version offered only within the device's min..max iOS and the 15..18 spoof range; free-text OS version rejected unless it parses via `gl_parse_version` and validates |
| Custom name | Display or `UIDevice name` text: not hooked in Phase 1 (N6). Treat as Phase 2 candidate; free text needs length and character validation |
| RAM / CPU / Storage | Phase 2 candidate, needs spoof-surface decision. They are NOT in the Phase 1 spoof surface, no verified data exists in the repo, and they would be new unverified leak and consistency surfaces (real values would contradict displayed ones). Do not promise. Read-only chips may show only values from a verified table, or be omitted |
| Phase 1 link | Only machine and OS version map to Phase 1 hooks (MGCopyAnswer, uname, sysctlbyname, UIDevice systemVersion, NSProcessInfo) and to the D-009 keys |

Built (CARD-005, first slice, for the shared profile only; NOT run on a device): a "Shared profile" section under Mode in Settings.

| Row | Behaviour |
|---|---|
| Saved | read-only: the stored profile (for example "iPhone 15, iOS 17.2.1"), "None", "Invalid" (file or value not valid) or "Cannot read" |
| Device | list built from `gl_devices[]` at runtime (marketing names; stores hw.machine) |
| iOS version | free text |
| Save shared profile | commits the typed text, validates with `gl_profile_make`, then writes `globalProfile`. A rejection names the reason (no device, not a version, or the device's allowed majors: its table range within 15..18), writes nothing and keeps the input |
| Remove shared profile | removes `globalProfile` whatever it holds; a missing key is not an error |

Device and version are a draft in memory until Save; it starts from the stored profile if valid, else empty. Not built: per-container profiles, custom name, board id and marketing chips, the OS Version chip, RAM, CPU, Storage.

### 2.5 Backlog modules (each: Phase 2 candidate)
| Module | Controls | API surface needed (UNVERIFIED) | Consistency / ownership notes | Privacy / safety concern |
|---|---|---|---|---|
| Battery | State picker, Low Power Mode toggle | `UIDevice` battery state/level, `NSProcessInfo lowPowerModeEnabled` (unverified) | Level and state must agree; LPM must agree with level | Low |
| Screen | Brightness override, proximity toggle, face-up toggle | `UIScreen brightness`, `UIDevice proximityState`, orientation (unverified) | Screen bounds/scale already a Known leak (architecture.md): a brightness override does not fix it | Low; changes behaviour of apps that dim or lock on proximity |
| Network | VPN status, Wi-Fi IP, Cellular IP, SSID, BSSID | getifaddrs, NEHotspotNetwork/CaptiveNetwork, VPN interface flags (unverified) | IP, SSID, BSSID must be mutually plausible and agree with Cellular status | HIGH: SSID/BSSID/IP are sensitive; flag for Overlord review before any backlog promotion |
| Cellular | Carrier, region, 5G/4G/3G | CoreTelephony carrier and radio-access-technology APIs (unverified) | Must agree with Preferred Country, Locale and Network | Medium: carrier/region identity; Overlord review |
| Locale | Placeholder only | NSLocale (unverified) | Must agree with Preferred Country and TimeZone | Low; placeholder, no controls defined yet |
| TimeZone | Zone picker | NSTimeZone / CFTimeZone (unverified) | Must agree with Locale and Preferred Country | Low to medium |
| Other | can-send-text flag, can-send-mail flag | `MFMessageComposeViewController canSendText`, `MFMailComposeViewController canSendMail` (unverified) | Independent flags | Low |
| Advanced privacy controls | Pasteboard read-block, Albums blacklist | `UIPasteboard`, Photos album enumeration (unverified) | Albums blacklist needs a per-container album list; ownership of that list is undefined | HIGH: touches clipboard and photo library data; flag for Overlord review before any promotion; behaviour on blocked reads (empty vs error) undefined |
| Misc | Preferred Country; Duplicate Settings and Contents across containers | Country: NSLocale region (unverified); Duplicate: Crane container copy (no Crane API verified) | Preferred Country drives Locale/Cellular defaults. "Duplicate Settings" copies Ghostlify keys only; "Contents" (app data) is Crane's domain and is NOT proposed | Duplicate Contents moves user data between containers: Overlord review, likely out of scope |

## 3. Delivery options (proposal only, Overlord decides)
Theos checks done (read-only): `/home/claude/theos/vendor/include/libprefs/prefs.h` references PreferenceLoader (line 5, 11); `/home/claude/theos/docs/NIC.html:99` lists a `preference_bundle` template; Cephei/CepheiPrefs/CepheiUI/Alderis frameworks exist under `/home/claude/theos/vendor/lib/` (e.g. `Cephei.framework/Headers/HBPreferences.h`, `CepheiPrefs.framework/Headers/HBListController.h`, `Alderis.framework/Headers/Alderis.h`); `/home/claude/theos/makefiles/instance/application.mk:21` sets `LOCAL_INSTALL_PATH = /Applications` (rootless prefix handling not read). AltList: no match found anywhere under `/home/claude/theos` (Grep): not present, UNVERIFIED as an external dependency.

| Aspect | PreferenceLoader bundle | Standalone companion app |
|---|---|---|
| Rootless install location | `/var/jb/Library/PreferenceLoader/Preferences/` entry plist + bundle (UNVERIFIED) | `/var/jb/Applications/Ghostlify.app` (UNVERIFIED; Theos app template default `/Applications`, application.mk:21) |
| Prefs storage | plist under `/var/jb/var/mobile/Library/Preferences` (UNVERIFIED) | its own prefs or shared plist; needs write access (UNVERIFIED) |
| Pros | Native Settings integration; Cephei/Alderis available in Theos vendor (verified present); small footprint | Rich UI (grid, tabs, toasts); app picker possible; independent of Settings |
| Cons | Settings runs sandboxed/limited; rich grid and tab bar hard to build; app picker awkward (would need AltList or custom list; AltList not in Theos tree) | Needs entitlements, signing with ldid (installed per docs/status.md, entitlement set UNVERIFIED); libSandy/XPC considerations for any Crane access (the current libSandy profile grants the helper mach lookup and read access to the Ghostlify plist, AllowedProcesses `["*"]`, D-006, D-012); larger attack surface |
| Reading Crane data (container list) | Not verified from Settings process | Not verified; may need libSandy plus libCrane (C1 header is local-only) |
| Fit with the screens above | Home/Config as lists; Device Model card as list with selector | All screens as designed |
| Proposed (not locked) | Start with PreferenceLoader for the minimal writer (machine, osVersion, Master Enable) (Phase 1 already has the `ghostlifyctl` CLI writer, D-012); companion app only if the grid UI is wanted | Overlord decision |

### 3.1 Decision note (CARD-001)
PreferenceLoader bundle chosen for the minimal shell. Proposed under CARD-001, confirmed by the Overlord with CARD-002. Reasons, from the table above: native Settings integration, small footprint, and no app entitlements or signing set to work out. The companion app is deferred until the grid UI is wanted.

What exists: `prefs/` (bundle `GhostlifyPrefs`) with one Home screen holding a Local/Global control, stored as the top-level string `uiMode` (`local` or `global`, default `local`) in the Ghostlify plist; schema version stays 1. CARD-005 added the "Shared profile" section below it (section 2.4). Tutorial, Preferred Country and Misc are not built.

Mode routing (CARD-003, `gl_root_apply_mode` in `src/GLStoreRoot.h`). A container is "chosen" only if it already has its own valid Ghostlify profile (Crane keys, else plist entry). Global never affects any other container (C3).

| Case | Result for a chosen container |
|---|---|
| `uiMode` is `local`, missing or unknown, or the file is missing, unreadable or not valid v1 | its own profile |
| `global` and a valid `globalProfile` | the shared profile |
| `global` and no `globalProfile` | its own profile |
| `global` and a `globalProfile` that is malformed or rejected by `gl_profile_make` | error: passthrough, no spoofing, log event `shared_invalid` |

A container without its own valid profile gets the same result as before (none or error); the shared profile is never applied to it.

`globalProfile` is an optional top-level key (schema version stays 1): a dict with the strings `machine` and `osVersion`. Its writers are `ghostlifyctl` (CARD-004) and the Settings "Shared profile" section (CARD-005), both through `gl_root_write_global`. The per-container and mode writers keep it, and these commands keep `uiMode`, `entries` and unknown top-level keys.

| Command | Output (exit 0) | Effect |
|---|---|---|
| `ghostlifyctl set --global <machine> <osVersion>` | `result=set` | sets or replaces `globalProfile`; creates a missing file |
| `ghostlifyctl get --global` | `found=yes` and `machine`, `marketing`, `model`, `os_version` lines, or `found=no` (no file or no key) | none |
| `ghostlifyctl clear --global` | `result=cleared`, or `result=absent` (no file or no key, nothing written) | removes `globalProfile`, whatever it holds |

Exit 1: wrong number of arguments. Exit 2: tuple rejected by `gl_profile_make` (the file is not read), a store file that is not valid v1, or (`get`) a stored value that is malformed or rejected. Exit 3: the file cannot be read or written. After exit 1, 2 or 3 the file is unchanged. The command logic is in `src/GLCtlGlobal.h`; it makes no Crane call.

Example:

```xml
<key>uiMode</key>
<string>global</string>
<key>globalProfile</key>
<dict>
    <key>machine</key>
    <string>iPhone14,2</string>
    <key>osVersion</key>
    <string>16.5</string>
</dict>
```

The profile is resolved once per process, so a mode or profile change applies at the next launch of the app.

Limits:
1. The footer texts in `prefs/Resources/Root.plist` describe Local, Global and the shared profile (CARD-005 wording not viewed on a device).
2. Fixed in CARD-002: `ghostlifyctl set/clear` writes keep `uiMode` and other top-level keys (`src/GLStoreRoot.h`). Host-tested against a CoreFoundation stand-in (`tests/CoreFoundation/`); device result in section 6. An OLDER installed `ghostlifyctl` still drops `uiMode`.
3. UI and CLI writes are unlocked read-modify-write (N4): a simultaneous write can lose one update, INCLUDING profile entries.
4. Settings access to this path: only the Overlord-reported result in section 6.
5. `control` has no Depends on PreferenceLoader because its package id on this device is UNVERIFIED (D-008 rule). Without PreferenceLoader the entry does not appear.

## Excluded (not in backlog)
Out of scope: DRM/anti-fraud/app-specific bypass or detection circumvention; CLAUDE.md C3 and the Project Brief out-of-scope list (docs/requirements.md "Out of scope"). These will NOT be built and have no backlog entry.
- Device Check integrity bypass: anti-fraud/DRM bypass.
- Automation Tool Check: app-specific detection bypass.
- Container path check: app-specific detection bypass.
- Screenshot-detection circumvention: detection circumvention.
- Telemetry/SDK spoofing: app-specific bypass, out of brief.
- Vendor/Advertising/Cloud Identity Token masking: identity-token masking, out of brief.

## 5. Open questions for the Overlord
1. Delivery: answered, PreferenceLoader bundle (section 3.1).
2. Settings storage (Phase 1 answer: a separate Ghostlify plist, D-012; Crane key persistence still UNVERIFIED): where do `ghostlify.machine` / `ghostlify.osVersion` live (inside Crane container settings per D-009, or a separate Ghostlify plist keyed by container id)? Requires an on-device check of Crane key persistence.
3. App Picker: approve "pick app -> pick its Crane container" as the C3-compatible model? Show system apps as disabled?
4. Which modules in 2.5 may be promoted to the backlog, and in what order? The Network, Advanced privacy controls and Duplicate Contents items need explicit review first.
5. RAM / CPU / Storage chips: omit, or keep as read-only values from a verified table?
6. Custom name: is it meant to change `UIDevice name`? (Not hooked in Phase 1, N6.)
7. Preferred Country: which modules does it drive, and who owns consistency with Locale, TimeZone and Cellular?
8. Do Apple system apps stay skipped (D-010) in the UI too?

## 6. NOT tested / NOT built
- Only the CARD-001 Home mode control, the CARD-003 mode routing, the CARD-004 `globalProfile` commands (section 3.1) and the CARD-005 Settings section (section 2.4) are implemented. The plist read/write, preservation and routing logic (`src/GLStoreRoot.h`) has host tests against a CoreFoundation stand-in (`tests/test_store.c`), as have the `--global` command logic (`src/GLCtlGlobal.h`) and the Settings decisions (`src/GLSharedUI.h`); `tools/ghostlifyctl/main.m`, the ObjC wrappers, `src/GLCraneProvider.m`, the Settings controller and `Root.plist` have no test. Nothing else in this document is implemented.
- CARD-002 device results, Overlord-reported, not independently verified: Settings kept Global after force-closing Settings; the plist held `uiMode=global`, version 1 and the `com.opera.OperaTouch|DEFAULT` entry (`iPhone14,2`, `16.5`); `ghostlifyctl set com.opera.OperaTouch --active iPhone14,2 16.5` returned `result=set` and kept `uiMode=global`.
- CARD-004 device results, Overlord-reported, not independently verified: Settings showed Mode on Global and the updated Local/Global text displayed cleanly; `ghostlifyctl set --global iPhone15,4 17.2.1` returned `result=set`; `get --global` returned `found=yes`, `machine=iPhone15,4`, `marketing=iPhone 15`, `model=D37AP`, `os_version=17.2.1`; `clear --global` returned `result=cleared`; Opera Touch showed iOS 16.7 on a browser-information website BEFORE the shared profile was set.
- That page result does not show spoofing. The container's own profile was last reported as `iPhone14,2` / `16.5`, so the page did not show it either. The cause is NOT established (it may be how the browser builds its user agent, or hooks not taking effect). In-app spoofing remains unconfirmed and needs a check with a device-info app.
- CARD-003 mode routing is NOT confirmed in any app on a device.
- The CARD-005 build (Settings "Shared profile" section and new footer texts) is NOT run on a device.
- NOT verified: the Preferences behaviour CARD-005 relies on (`valuesDataSource` / `titlesDataSource` in `Root.plist`, `PSListItemsController` calling the setter, end-editing committing the text field, the draft surviving the return from the list).
- NOT verified: every API surface in 2.5; PreferenceLoader and companion-app paths and entitlements; AltList availability; Crane persistence of unknown keys (D-009); Settings access to the prefs paths beyond the reported result above; libSandy/XPC behaviour from a companion app.
- NOT verified: hardware specs (RAM, CPU, Storage) for any model; no values are supplied here.
- Phase 1 device evidence is a partial, Overlord-reported run (install, some `ghostlifyctl` commands, Opera launch); hook behaviour in apps is NOT tested (docs/status.md, docs/smoke-test.md).
