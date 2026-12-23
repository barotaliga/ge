Status: done
Milestone: **A game's loose files are taken in with its packs**: Return to Castle Wolfenstein keeps its list of translations beside its packs, and the import leaves it behind
Exit: the content `Profile` (`games/shooters_edge/classic/content`) names a game's loose files by path, none for every other game; the import copies them as they are and lists them with what it took; Return to Castle Wolfenstein's row names `scripts/translation.cfg`; an install taken in before picks it up at its next check; held by the import's own test
Labs: `se-rtcw-menu`

**Built (2026-12-23).** The HUD's words and a server's lines are only in that loose file (M77ep), so
a game taken in stayed English there. A content row now names such files
(`Profile::loose_files`), and the import copies them and nothing else that is loose. A game plays
from its copy, so its source is not pointed at again: opening a copy made earlier takes the missing
file, once, from the folder the game came from while that is still there (`take_loose_files`); an
install pointed at again picks it up too.

Next: none.
