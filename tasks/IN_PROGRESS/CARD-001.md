# CARD-001: Phase 2 UI shell (UI-01, mode placeholder)

## Objective
Scaffold the minimal PreferenceLoader bundle `GhostlifyPrefs` with one Home screen holding a Local/Global mode placeholder, read from and written to the Ghostlify plist at `GLStorePlistPath()` (`/var/jb/var/mobile/Library/Preferences/com.timigami.ghostlify.plist`).

## Allowed files
`prefs/` (new), `Makefile` (subproject wiring only), `docs/ui-spec.md`, `tasks/BACKLOG.md`, `tasks/IN_PROGRESS/`, `tasks/evidence/`. `control` is allowed by the Overlord's card but left unchanged (ui-spec 3.1, limit 5).

## Non-goals
No change to `Tweak.xm`, `src/`, `tools/`, `README.md` or `LICENSE`. No hook logic. Nothing under docs/ui-spec.md, section Excluded.

## Acceptance criteria
- `./scripts/check.sh` exits 0.
- arm64 device build in a copy (`make package FINALPACKAGE=1`) compiles cleanly.
- No `.tbd`, `libCrane.h` or `.deb` tracked.
