---
type: Added
title: Several players' demos of one match are one row in DEMOS
---

Recordings of one match are one row, also when one begins late or stops early, with how many views there are. Point at a player's name in the scores or on the board and click to watch through his eyes: his own recording when it is there. In code: `RecordingsPage::chosen_copies`, `RecordingStart::who`, `RecordingsPage::lit_player`, `RecordingsSetup::named_board` and `Boxes::names`; `stands_before` takes the two marks.
