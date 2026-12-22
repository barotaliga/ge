Status: in progress
Milestone: **Every pack of an install taken in**: a game whose programs each have packs of their own comes in whole
Exit: a content row names the other stems its packs go by (`Profile::more_stems`), and taking the game in copies every numbered pack by them; an install taken in before is taken in again once
Labs: none (`tests/classic_content_import_test.cpp`)

**Built (2026-12-22).** Taking a game in copied the packs named by the row's one stem (`pak0`,
`pak1`, ...). Return to Castle Wolfenstein's programs share the first pack and each load their own
beside it (`sp_pak1`, `mp_pak0`, ...), so an install came in without its menus, HUD and sounds. The
row now lists those stems. The taken file keeps the list it was made with, so a source taken in by
an earlier version is read again, and what is already there is left alone.

Next: none.
