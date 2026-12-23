# CARD-005: shared profile picker in Settings (first slice of UI-04)

## Objective
In Settings > Ghostlify, pick, save and remove the shared profile (`globalProfile`). `docs/FEATURE_MAP.md` lists `src/GLCtlGlobal.h`; the CARD-004 device results are recorded.

## Allowed files
`prefs/`, `src/` (what the section needs), `tests/`, `docs/FEATURE_MAP.md`, `docs/ui-spec.md`, `tasks/BACKLOG.md`, `tasks/IN_PROGRESS/`, `tasks/evidence/`.

## Non-goals
No custom name, RAM, CPU or Storage. No change to `Tweak.xm`, `tools/`, `control`, `README.md`, `LICENSE`, the makefiles or `scripts/`. Nothing under docs/ui-spec.md, section Excluded.

## Acceptance criteria
- Only a pair `gl_profile_make` accepts is stored; a rejected or failed save leaves the file unchanged.
- Save and remove keep `uiMode`, all entries and unknown keys.
- Host tests pass as root and as a normal user; mutation checks go RED, then restore byte-identical GREEN.
- `./scripts/check.sh` exits 0; rsync-copy device build (`make package FINALPACKAGE=1`) passes for arm64.
- No `.tbd`, `libCrane.h` or `.deb` tracked.
