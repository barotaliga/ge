Status: done
Milestone: **A download told in full on every joining screen**: the file's share, the time left, the bytes come and the rate while a server's files come down in Quake, QuakeWorld and Quake II
Exit: the joining screens of `q1/` and `q2/` place `client::download_words` (`games/shooters_edge/client/download_words.hpp`) in their own letters in the modern look; the classic look keeps each game's own line
Labs: none (`tests/shooters_edge_download_box_test.cpp`, `tests/shooters_edge_download_words_test.cpp`, `tests/shooters_edge_remote_join_test.cpp`)

The shell's and the modules' code (GPL-2.0-or-later).

**Built (2026-12-23).** These games join from the console, so the words stand in a box over it in
the loaded game's glyphs (`client/download_box.hpp`), the console's last line and bar kept. Each
module tells what comes (`NetModule::remote_fetching`), over the web or from the server; the pace
leaves out bytes kept from a download cut short (`JoinShown::held`). A QuakeWorld or Quake II server
that sends blocks tells a share and no size, so the size is worked out from the two. In classic
mode the console's last line stands alone.

**Off by default (2026-12-23).** Quake and Quake II offer the box as `scr_downloadbox`, 0 by
default; a game that does not register it has none.

Next: none.
