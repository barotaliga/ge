Status: done
Milestone: **A server's greeting while its level loads, in every game**: its message of the day and name on the loading picture
Exit: the shared loading page takes the server's name and greeting from the join, whatever the game's protocol calls them
Labs: none (a test of the loading page)

`games/shooters_edge/client/join/join_greeting.hpp` reads the server's name, greeting and the level's title from
any join (`hostname` or `sv_hostname`, `motd`, or what the protocol sends apart) and draws them over the
loading page of a game with no picture of its own; Quake III Arena writes them over its level's picture.
A joined server's level now loads under that page, where the last frame used to stand still. Our servers
tell `sv_motd` to Quake, QuakeWorld and Quake II clients too. The page is off until `scr_greeting 1`
asks for it, and classic mode never shows it: a level loads under the console, as those games did. Moving Return to Castle Wolfenstein onto it is M77fz.
