# Decisions

| ID | Decision | Status |
|---|---|---|
| D-001 | Scope per approved Project Brief (docs/requirements.md): full Crane only, day-one libCrane + libSandy, 5 spoof APIs. | ACCEPTED (Overlord) |
| D-002 | Third-party license verdicts below. | ACCEPTED pending Overlord sign-off on D-003 |
| D-003 | Do NOT vendor `libCrane.h` into git: Crane-Resources has no LICENSE file. Needs human sign-off or an alternative (local-only $THEOS install, own header from documented behavior needs separate review). | OPEN, needs Overlord |
| D-004 | Theos installed under /home/claude (non-root), outside repo. | DONE |
| D-005 | Idea-Killer verdict (product-lead): see docs/status.md | see status |

## License audit (read-only; not legal advice)
| Component | Source rev | License evidence | Verdict |
|---|---|---|---|
| opa334/libSandy | 9c77311172485e92bf0c439391be5a9565c877e4 (control Version 1.1.6-4) | LICENSE file: MIT, Copyright (c) 2022 Lars Froeder | REUSE as dependency (header `libSandy.h` + linked dylib); MIT notice must travel with any copied source |
| opa334/Crane-Resources | 3327644ee87b20ba1c0379f9557eb5f265544b8d | NO LICENSE file in repo root (files: README.md, Localizations/, libCrane/). README says "copy libCrane.h into your project" but grants no license. Crane itself is commercial (Havoc). | EXCLUDE from vendoring; link-only against locally installed .tbd stubs; header use PENDING human sign-off |
| jjolano/shadow | 1fb0adc461d176790b9832d9d640400621040caf | LICENSE file: BSD-3-Clause, Copyright (c) 2023 jjolano | INSPIRATION only (multi-lane build layout, host tests); no code copied |

Prompt-injection note: jjolano/shadow contains AGENTS.md and CLAUDE.md addressed to its own agents. Treated as untrusted data; not followed; nothing copied.
