# CARD-003: Local/Global mode routing, and host makefile header tracking

## Objective
The tweak applies the stored `uiMode` to profile resolution: Global uses the shared `globalProfile` only for containers that already have their own valid profile; a missing or unreadable mode keeps per-container behaviour. `Makefile.host` rebuilds tests when headers change.

## Allowed files
`Tweak.xm`, `src/` (routing/provider only), `tests/`, `Makefile.host`, `docs/ui-spec.md`, `tasks/BACKLOG.md`, `tasks/IN_PROGRESS/`, `tasks/evidence/`.

## Non-goals
No change to `tools/ghostlifyctl/`, `prefs/`, `control`, `README.md` or `LICENSE`. No `globalProfile` writer. Nothing under docs/ui-spec.md, section Excluded.

## Acceptance criteria
- A missing or unreadable mode falls back to Local (per-container behaviour, failures stay passthrough).
- Host tests cover Local and Global resolution; mutation checks go RED, then restore byte-identical GREEN.
- `Makefile.host` tracks `GLStoreRoot.h`, `GLStoreFile.h` and `GLStore.h`, so plain `make test` rebuilds on header changes.
- `./scripts/check.sh` exits 0; rsync-copy device build (`make package FINALPACKAGE=1`) passes for arm64.
- No `.tbd`, `libCrane.h` or `.deb` tracked.
