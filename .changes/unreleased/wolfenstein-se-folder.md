---
type: Fixed
title: Wolfenstein's saves and match log stay in your own folder's `se`
---

With Return to Castle Wolfenstein played from a folder of your own (`fs_data_game`), saved games, the
match log and the bots' maps now go in the `se` folder inside it, like everything else, and your own
files are only read. A saved game you put in `main/saves` yourself still loads. A server also takes
`g_log` from its command line and `server.cfg`, where it was ignored before.
