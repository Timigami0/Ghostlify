# Backlog

Seeded from `docs/ui-spec.md` sections 2.1 to 2.5. Every item is a Phase 2 UI item. Only UI-01 (Local/Global mode, CARD-001 to CARD-004) and a first slice of UI-04 (shared profile picker, CARD-005, not run on a device) have code; the rest are candidates with nothing implemented.
Promotion to an active card requires Overlord approval.
Delivery: PreferenceLoader bundle, proposed under CARD-001 and confirmed by the Overlord with CARD-002 (ui-spec section 3.1).

| ID | Title | ui-spec | Status | Constraint / review flag |
|---|---|---|---|---|
| UI-01 | Home Screen | 2.1 | in progress: CARD-001 (mode placeholder), CARD-002 (mode kept across CLI writes), CARD-003 (mode routing in the tweak), CARD-004 (`globalProfile` commands in ghostlifyctl, footer text); tutorial, Preferred Country and Misc not built | "Global" must not imply per-app targeting |
| UI-02 | App Picker | 2.2 | candidate, not promoted | Needs Overlord confirmation (C3): pick app, then its Crane container; system apps shown disabled |
| UI-03 | Configuration Overview | 2.3 | candidate, not promoted | "Global" resolves to chosen Crane containers only (C3); Apply disabled while any validator fails |
| UI-04 | Device Model card | 2.4 | in progress: CARD-005 (shared profile picker); the rest of the card is open | Offer only validated table tuples; custom name not hooked in Phase 1 (N6); RAM/CPU/Storage need a spoof-surface decision |
| UI-05 | Battery | 2.5 | candidate, not promoted | Concern: Low. Level, state and Low Power Mode must agree |
| UI-06 | Screen | 2.5 | candidate, not promoted | Concern: Low; changes behaviour of apps that dim or lock on proximity |
| UI-07 | Network | 2.5 | candidate, not promoted | Concern: HIGH (SSID, BSSID, IP are sensitive). Overlord review before promotion |
| UI-08 | Cellular | 2.5 | candidate, not promoted | Concern: Medium (carrier/region identity). Overlord review |
| UI-09 | Locale (placeholder) | 2.5 | candidate, not promoted | Concern: Low. No controls defined yet; must agree with Preferred Country and TimeZone |
| UI-10 | TimeZone | 2.5 | candidate, not promoted | Concern: Low to medium. Must agree with Locale and Preferred Country |
| UI-11 | Other (can-send-text, can-send-mail) | 2.5 | candidate, not promoted | Concern: Low. Independent flags |
| UI-12 | Advanced privacy controls | 2.5 | candidate, not promoted | Concern: HIGH (clipboard and photo library data). Overlord review before promotion; blocked-read behaviour undefined |
| UI-13 | Misc: Preferred Country, Duplicate Settings | 2.5 | candidate, not promoted | Duplicate Settings copies Ghostlify keys only; Preferred Country drives Locale/Cellular defaults |

Excluded items: see docs/ui-spec.md, section Excluded.
