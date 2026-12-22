Status: in progress
Milestone: **Music a game directs itself**: its module says frame by frame which file plays, from where and how loud, and is told when the file has ended
Exit: a game's screen answers `GameScreen::direct_music` with a packed file, whether it goes round, a restart count and the loudness of the music and of every other sound; the window plays it on the music's bus, tells its end once, and keeps the player's volumes, `music`, `cd` and the off switch in force
Labs: none (`tests/shooters_edge_directed_music_test.cpp`)

**Built (2026-12-22).** `client/directed_music.hpp` plays the file a game's screen names, read out of
its packs and decoded on a worker (WAV, FLAC or Ogg Vorbis). The same file begins again when the
count changes; one that does not go round tells its end in one frame, and one the packs lack is over
at once. The two loudnesses multiply the player's faders and are gone when nobody asks: a game left
or a level loading. A track the player starts, a movie or the off switch is heard instead, and the
game's file keeps its place and its end until then. The menu's clicks moved to a bus of their own,
so a game that dims its sounds leaves them alone. A game that directs nothing plays its level's
track as before.

Next: the campaign's calm, tense and fighting music through it.
