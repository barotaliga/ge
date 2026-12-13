# menu-config-controls: audit

Auditor: the GPL-tier refactor thread for shared code and labs, 2026-12-13.
Our code: PR 2569, branch `claude/project-thread-ua1ez5`, read read-only at head `e025fdbb0`.
Method: each file of ours was read side by side with every file the reference read covers, and
`node tools/similarity.mjs compare` was run blind for every pair of ours against each of them.
Every identifier in this record's Names list was searched for in the code of ours.

| File of ours | Verdict | Notes |
| --- | --- | --- |
| `engine/ui/menu_config_pages.hpp` | no resemblance | 0 fail, 0 warn. |
| `engine/ui/menu_config_pages.cpp` | no resemblance | 0 fail, 0 warn at this head. An earlier head failed the page fill (struct 0.41) and warned on the name cleaner (0.81) and the save (0.61). It was rewritten: the file list is gathered into one map keyed by the folded name, the fill copies, transforms and then settles the focus, the name cleaner removes a set of dropped characters, and the save goes through a typed-text helper. |
| `engine/ui/menu_controls.hpp` | no resemblance | 0 fail. One warn on the leading comment block only. |
| `engine/ui/menu_controls.cpp` | no resemblance | 0 fail, 0 warn at this head. An earlier head failed the key lookup (struct 0.83, names 0.33) and warned on the constructor, the row lookup and the event handler (0.64 to 0.68). It was rewritten: the binds are walked against a spellings helper, the constructor is assembled from small row builders, the row lookup parses with a number reader, and the handler is a switch. |
| `engine/ui/menu_settings.hpp`, `.cpp` (the page list and the tab swap added here) | no resemblance | 0 fail. Comment-block warns only, and one struct warn of 0.30 on the header's file scope with names 0.09. |

Names: no name from this record's Names list appears in the code this PR adds. One does appear in
code already on main: the keys-to-text helper in the settings rows header (landed with the
settings rows, PR 2561) carries the same name as one reference function. It is a plain
description of what it does and its body passes the compare, but a rename in a follow-up would
keep the names apart.

Disclosure: the implementer reports that a text search over the docs folder for an old function
name matched one line of this record's source file, its Names list. It read nothing more of that
file, chose its new names itself, and now keeps the clean-room folder out of its searches. The
names check above found none of the listed names in the new code, so the slip carried nothing.

Verdict: no resemblance at head `e025fdbb0`. The record can be kept, and the PR can land.
