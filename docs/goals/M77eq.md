Status: done
Milestone: **The server list filtered by what a game's servers say of their rules**: a game names the marks its servers answer with, and the list shows or hides servers by them
Exit: a game hands the browser its own filters (a name, the word in a server's answer, which value hides it) beside the shared ones; Return to Castle Wolfenstein's four (friendly fire, limited lives, tournament, lag compensation) are handed in by M77dj
Labs: none (`tests/serverlist_server_browser_test.cpp`)

Found in Return to Castle Wolfenstein's server list (M77j). Built 2026-12-23 by a session that read no
GPL source.

`BrowserGame::filters` (`engine/serverlist/server_browser.hpp`, `GameFilter`; `docs/networking.md` § The
server browser page). A filter names the info word, what a server that does not send it is taken to
say, and its choices: the setting's value, the words shown, and the value that hides a server or the
one value that does not. The choice is the game's own setting, so a config keeps it. The modern look
draws the filters as a row of boxes with their keys; a game's own look reads `filters()` and
`filter_words()` and gives its boxes back as `Press::filter`.

Next: M77dj, the four filters, by a session that writes GPL-3.0-or-later code.
