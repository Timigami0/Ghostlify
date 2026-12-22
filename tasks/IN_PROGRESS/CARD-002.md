# CARD-002: preserve UI mode across CLI writes, with host tests

## Objective
`ghostlifyctl set/clear` keeps the Local/Global key `uiMode` in the Ghostlify plist, an invalid or unreadable file is never rewritten, and host tests with mutation checks cover mode read/write and preservation.

## Allowed files
`src/` (store read/write only), `tools/ghostlifyctl/`, `prefs/`, `tests/`, `docs/ui-spec.md`, `tasks/BACKLOG.md`, `tasks/IN_PROGRESS/`, `tasks/evidence/`.

## Non-goals
No `Tweak.xm` hook routing, `README.md`, `LICENSE` or `control`. Nothing under docs/ui-spec.md, section Excluded.

## Acceptance criteria
- set/clear preserves any existing mode key; invalid or unreadable plist fails closed without overwriting.
- Host tests cover mode persistence across set/clear and invalid-file safety; mutation checks go RED, then restore byte-identical GREEN.
- `./scripts/check.sh` exits 0; rsync-copy device build (`make package FINALPACKAGE=1`) passes for arm64.
- No `.tbd`, `libCrane.h` or `.deb` tracked.
