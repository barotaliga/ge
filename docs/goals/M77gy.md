Status: done
Milestone: **The remix's menu, crosshair and Quake III Arena extras in Return to Castle Wolfenstein, and its menu and crosshairs in the Quake games**: every `cr_` setting but the monsters' works in both directions
Exit: `cr_menu` and `cr_crosshair` name any of the four games in any of the four, each seen in the window; `cr_awards`, `cr_hurt` and `cr_hitsound` act in a match of Return to Castle Wolfenstein's
Labs: `se-remix`

**The menu, in any game.** `cr_menu` offers all four games everywhere. A game whose menu is no classic set of
pictures (Quake III Arena, Return to Castle Wolfenstein) lends its whole look: `client/remix/remix_pictures.hpp`'s
`take_menu_look` loads it, `GameMenu::wear` draws the played game's pages in it (`menu/own_look.hpp`'s `WornLook`,
`worn_page`). In a game with a look of its own, that look stands aside for the one worn. The pages and their settings
stay the played game's.

**Shooter's Edge's own too** (`cr_menu se`, every game). It took the place of `menu_look`: one setting says whose
menus are drawn. It needs no second game and no remix (`other_menu` keeps it out of what the remix asks for), acts at
once, and sets a game's look and a mod's own menus aside (`GameMenu::ours`). `shooters_edge_menu_pages_test` draws the
older three games' pages with it and asks every game of the build for its menu row.

**Its pictures come from that game's install alone** (`lone_game_files`): both games of the third family keep other
pictures under the same names (`gfx/2d/crosshaira`), so the remix's search path, the played game's files first, gave
the wrong ones.

**The player's screen is his in a recording too.** A recording behind the main menu, or a server that tells no remix,
turned `cr_menu`, `cr_crosshair`, `cr_hurt` and `cr_hitsound` off with the rest; now those four stay on
(`ServerRemix::of`), and the level is still read as the server's own (`level_remixed`).

**The crosshair** names all four games too. Seen in Quake, Quake II and Return to Castle Wolfenstein with other games' marks.

**In Return to Castle Wolfenstein** (`games/rtcw/client/`): the match's and the campaign's screens draw the borrowed mark at
its own size, tinted as their own marks are; the knife's dot, the scopes and the cross over a friend stay. Its
snapshots are counted into blows, hits and kills (`rtcw_own_fight.hpp`) and told by `voice_standing`. Medals are judged
by the enemies put down, since a match gives points for objectives too. The campaign has no medals, and its server
tells no harm dealt, so there only bullets that strike a body beep. Seen in a hosted match: the mark, the blood; the
medals are held by a test, the beep was not listened to.

`cr_bots q3` stays out: this game's matches have bots of their own, and the setting's help says so.

**`cr_menu se` in Return to Castle Wolfenstein's window** (2026-12-27): the root, the strip in a level, a match's
team page, the campaign's briefing and every page under them were looked at; `rtcw_look_test` draws every page.
SETUP held the older games' shirt, pants, skin and axe in either look: it now holds the name, how things are picked
up, reloading and the chat of one's own side. NEW GAME offered no map until a match had been joined, since the
campaign's packs hold none: the adapter now tells the page the maps of a match's own packs.
