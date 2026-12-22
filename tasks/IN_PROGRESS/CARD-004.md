# CARD-004: globalProfile commands in ghostlifyctl, and the Settings footer text

## Objective
`ghostlifyctl` sets, reads and clears the optional `globalProfile` key, keeping `uiMode` and all container entries. The Settings footer no longer says the mode has no effect.

## Allowed files
`tools/ghostlifyctl/`, `src/` (globalProfile helpers only), `prefs/` (footer string only), `tests/`, `docs/ui-spec.md`, `tasks/BACKLOG.md`, `tasks/IN_PROGRESS/`, `tasks/evidence/`.

## Non-goals
No change to `Tweak.xm`, `control`, `README.md` or `LICENSE`. Nothing under docs/ui-spec.md, section Excluded.

## Acceptance criteria
- Invalid machine/OS input is rejected without modifying the plist.
- Set, replace and clear of `globalProfile` keep `uiMode` and all entries, and the other writers keep `globalProfile`.
- Host tests cover valid, invalid and missing cases; mutation checks go RED, then restore byte-identical GREEN.
- `./scripts/check.sh` exits 0; rsync-copy device build (`make package FINALPACKAGE=1`) passes for arm64.
- No `.tbd`, `libCrane.h` or `.deb` tracked.
