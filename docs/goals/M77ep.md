Status: done
Milestone: **Return to Castle Wolfenstein in its other languages**: `cl_language` picks French, German, Italian or Spanish for the match's texts and the names of the keys
Exit: a match's words on the HUD, the pages and the console are the packs' own translations (`scripts/translation.cfg` and the pages' folders by language), keys are shown by that language's names, and English stays the default; a word the packs do not translate stays English
Labs: `se-rtcw-menu`

The last of the settings M77j lists. It needs packs that carry the translations: the later update's do.

## What it does

`games/rtcw/hud/rtcw_language` reads what the mounted packs hold: the two lists under `scripts/`, and the
packs' own pages in English beside the same pages in the language, item by item, so that a button's
word is found though no list has it. The multiplayer packs are asked even while the campaign is
played: the lists are in them. Everything the match says goes through `rtcw_say`: the HUD, the
board, the deaths, the loading page, a server's lines where their marks ask for it, our own menu.
`rtcw_key_names.cpp` has the keys. The packs' speech and the campaign's texts are in one language
only, so they stay as they are.

`LANGUAGE` stands on the VIEW page; a change is seen at once, in a match too.
