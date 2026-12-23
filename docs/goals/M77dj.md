Status: open
Milestone: **Return to Castle Wolfenstein's four server filters in its server list**: friendly fire, limited lives, tournament and lag compensation, on the shared list
Exit: JOIN A GAME in the module shows the four, each its own setting kept by the config; a server is shown or hidden by what it answers; held by a test
Labs: `se-browser`
Priority: 60

The module's side of M77eq. A session that writes GPL-3.0-or-later code does it (`lift` § One licence
per session). The steps:

1. Where the module fills its `BrowserGame`, fill `filters` with four `GameFilter`s: `name` as the
   player reads it, `key` the word its servers answer with, `setting` the original's setting name,
   `all` that setting's value for "show every server", and a `FilterChoice` for each other value it
   has (`at`, `words`, `value`, `all_but`). `unsaid` is what a server that does not send the word
   means. The example over `GameFilter` in `engine/browser/server_browser.hpp` is a full one. The list
   has no such filter unless a game hands it in, so no other game's list changes; each starts at `all`.
2. Register the four settings in the module's layer, kept in the config (`console::kArchive`), before the
   page opens. Without that the page still works but forgets the choice.
3. Check that the module's status reader keeps those words in `ServerInfo::keys`: the filter reads
   nothing else. A list built from the short info answer has to carry them too. Words that only
   another question's answer holds come by `net::ServerQuery::more` (M77gc).
4. The keys: 1 to 4 set `BrowserInput::filter` to 0 to 3 where the module turns keys into a
   `BrowserInput`. If the module draws its own look, draw each from `filters()` and `filter_words(i)`
   and hand its box back as `{Press::filter, box, {}, i}`. Shooter's Edge's own page takes the
   filters from M77gc on; its names are there.
5. Test: servers that say yes, no and nothing, each choice stepped; the setting kept over a restart.
