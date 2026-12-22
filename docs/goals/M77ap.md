Status: in progress
Milestone: **A game's page over the level**: a briefing, a notebook or a paper read gets the keys and the pointer while the level goes on or stands still
Exit: a game's screen says its page is up (`GameScreen::page`), reads the frame's keys and pointer (`page_input`) before the menu does, and is drawn over the HUD (`draw_page`); no bind runs and the player does not move under it
Labs: none (`tests/shooters_edge_game_page_test.cpp`)

**Built (2026-12-22).** The window asks each game's screen once a frame whether a page of its own is
up over the level played or joined. While one is, every key and the pointer are the page's: no bind
runs, F1 to F12 with them, the player neither moves nor turns, the mouse is let go as a menu lets it
go, and ESCAPE opens the menu only when the page did nothing with it. The console's key still opens
the console, and the main menu and the console are drawn over the page. A page that asks for it
stands the level still for a player alone in it, hosted in the window or joined on the window's own
server, which hears it as an open menu. A game whose screen has no page plays as before.

Next: the campaign's briefing, notebook and papers as such pages.
