# CARD-001 evidence (commands run by the worker)

tx hashes: none, UI only.

## Checked
- Device build in a copy (`/home/claude/work/card001/src`, `make clean; make package FINALPACKAGE=1`): exit 0. No compiler warnings or errors; `grep -iE "warning|error"` on the log shows only the known linker "incompatible arm64e ABI compiler" lines (23). Theos notice: no plutil/ply, XML plists not optimized.
- `com.timigami.ghostlify_0.0.1_iphoneos-arm64.deb`: 32966 bytes, sha256 `5867161a00973d86dd26f1a78d5d67653183da8f57da633637b6def313d98959`.
- `dpkg-deb -c` lists, under `var/jb/`: `Library/PreferenceBundles/GhostlifyPrefs.bundle/{GhostlifyPrefs,Info.plist,Root.plist}`, `Library/PreferenceLoader/Preferences/GhostlifyPrefs.plist`, `Library/MobileSubstrate/DynamicLibraries/Ghostlify.{dylib,plist}`, `usr/bin/ghostlifyctl`, `Library/libSandy/Ghostlify.plist`.
- `lipo -info`: `GhostlifyPrefs`, `ghostlifyctl`, `Ghostlify.dylib` are each arm64 arm64e.
- The three new packaged plists parse (python3 plistlib). `strings` on the bundle binary shows `GLPRootListController`, `uiMode`, `local`, `global` and the plist path, matching Info.plist, the entry plist and Root.plist.
- `./scripts/check.sh`: exit 0.
- `git ls-files` has no `.tbd`, `.deb` or `libCrane.h`.

## NOT tested
- Nothing run on a device: entry appearing in Settings, bundle loading, segment control, alert, reload after a failed write.
- Read/write behaviour of `GLUIModeStore` is compile-checked only (no Foundation on this Linux host; no host test, `tests/` out of scope). No mutation check.
- Settings process read/write access to the plist path on Dopamine.
- PreferenceLoader presence and package id on the device.

## Verifier verdict
PASS (fresh read-only verifier, static review, no commands or device run), reject_count 0.
