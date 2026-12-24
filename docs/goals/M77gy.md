Status: in progress
Milestone: **The remix's menu, crosshair and Quake III Arena extras in Return to Castle Wolfenstein, and its menu and crosshairs in the Quake games**: every `cr_` setting but the monsters' works in both directions
Exit: `cr_menu` and `cr_crosshair` name any of the four games in any of the four, each seen in the window; `cr_awards`, `cr_hurt` and `cr_hitsound` act in a match of Return to Castle Wolfenstein's
Labs: `se-remix`

**The menu, in any game.** `cr_menu` offers all four games everywhere. A game whose menu is no classic set of
pictures (Quake III Arena, Return to Castle Wolfenstein) lends its whole look: `client/remix_pictures.hpp`'s
`take_menu_look` loads it, `GameMenu::wear` draws the played game's pages in it (`menu/own_look.hpp`'s `WornLook`,
`worn_page`). In a game with a look of its own, that look stands aside for the one worn. The pages and their settings
stay the played game's.

**Its pictures come from that game's install alone** (`lone_game_files`): both games of the third family keep other
pictures under the same names (`gfx/2d/crosshaira`), so the remix's search path, the played game's files first, gave
the wrong ones.

**The player's screen is his in a recording too.** A recording behind the main menu, or a server that tells no remix,
turned `cr_menu`, `cr_crosshair`, `cr_hurt` and `cr_hitsound` off with the rest; now those four stay on
(`ServerRemix::of`), and the level is still read as the server's own (`level_remixed`).

**The crosshair** names all four games too. Seen in Quake and Quake II with each other game's marks.

**Left, in `rtcw/client/`:**

- its screens draw their own mark though the borrowed ones reach them (`ClassicPictures::crosshair`);
- its `voice_standing` tells neither wounds (`hurts`, or `blows` with their cost and way) nor what the awards are
  judged by (`melee`, `precise`, `precise_rounds`); whether it tells `hits` is not known.

`cr_bots q3` stays out: this game's matches have bots of their own, and the setting's help says so.
