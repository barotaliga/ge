Status: open
Milestone: **A game's loose files are taken in with its packs**: Return to Castle Wolfenstein keeps its list of translations beside its packs, and the import leaves it behind
Exit: the content `Profile` (`games/shooters_edge/classic/content`) names a game's loose files by path, none for every other game; the import copies them as they are and lists them with what it took; Return to Castle Wolfenstein's row names `scripts/translation.cfg`; an install taken in before picks it up at its next check; held by the import's own test
Labs: `se-rtcw-menu`

Found by M77ep: `cl_language` translates the pages' labels from the packs alone, but the HUD's words
and a server's lines are only in that file. Until this lands, a player copies it by hand to
`main/scripts/translation.cfg` in the game's data folder.
