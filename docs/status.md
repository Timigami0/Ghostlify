# Status

Phase: Gate 1 (Project Brief + Idea-Killer + toolchain). No commits, no staging, no pushes. No tweak source written.

## Identity
Login Timigami0 (via `gh api user`); origin Timigami0/Ghostlify; branch claude/brave-ride-svw146. `gh auth status` still reports GH_TOKEN invalid (token is proxy-injected; API calls work). README.md and LICENSE untouched.

## Toolchain (installed as non-root user `claude`, under /home/claude; $THEOS=/home/claude/theos)
| Item | Version / rev | Checked | NOT tested |
|---|---|---|---|
| Theos | bdd2cd1d2fb7b749d43e4bd97df2e36fa2343bdd (shallow clone + submodules); install-theos NOT run (it calls sudo apt); steps done manually after reading it | clone OK | `make`, `make package` |
| theos/sdks | 0222fd5413cf4b9af096f37b4621afa2688572f7; only iPhoneOS15.6 and 16.5 SDKs copied | dirs present | linking against them |
| iOS toolchain | L1ghtmann/llvm-project release "latest" x86_64, clang 11.1.0; tarball sha256 a72a7a577e2fbe2838b6b5e9c72034fa7d114af96f0e1d4b016f18730ce4056e | `clang -target arm64-apple-ios15.0 -c` and `arm64e` on an empty C file: both produced Mach-O objects | linking, ObjC/Logos compile, arm64e ABI, signing |
| ldid (Procursus) | source v2.1.5-procursus8 cloned; NOT BUILT | n/a | everything. BLOCKED: needs libplist-2.0 dev (and libtool to build it); not on approved list |
| fakeroot, rsync | NOT installed | confirmed missing | BLOCKED: Theos `make package` needs them; need sudo apt, not approved |
| libSandy | header libSandy.h installed to $THEOS/include (rev 9c77311, 1.1.6-4); dylib NOT built | header present | libsandy.dylib build (needs ldid), runtime behaviour |
| libCrane tbd | libcrane.tbd + rootless tbd installed from Crane-Resources 3327644 into $THEOS/lib; libCrane.h NOT copied anywhere | files present | linking, runtime |

## Idea-Killer verdict
PROCEED with conditions (product-lead, read-only, docs-only evidence; nothing verified on network/device).
- C1: Overlord decides D-003 (Crane-Resources license) before any libCrane.h enters git; default = local-only under $THEOS.
- C2: Overlord approves fakeroot, rsync, libplist/libtool and building ldid; until then only host-test tasks are buildable.
- C3: Task 1 records ownership/consent scope: profiles apply only to user-chosen Crane containers; no per-app target lists, no jailbreak-detection hiding.
Top risks: libSandy/Crane XPC timing at launch (mixed answers within one process violate FR-5); license gap; arm64e untestable on iPhone 8 (clang 11.1 age); spoof leaks via sysctl MIB/syscalls; nothing on-device tested.
