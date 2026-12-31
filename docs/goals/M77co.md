Status: done
Milestone: **Words for the player aimed at and for whoever hurt you last, in every classic game**: said at once, or in a chat line that names the player
Exit: the words and their keys live in `games/shooters_edge/classic`, a game hands in who is aimed at, who hurt the player last and a player's name; the two third-generation games use it, and QuakeWorld and Quake II get it
Labs: none (a test in each game)

`games/shooters_edge/classic/target_words.hpp` holds the words (`tell_target`, `tell_attacker`) and the
chat lines that name the player (`messagemode3`, `messagemode4` and our own names for them). Quake III
Arena says them privately; Quake, QuakeWorld and Quake II, whose servers have no private word, say them
aloud with the name in front (`client/chat/aimed_player.hpp`: who is aimed at by the crosshair's name, who hurt
the player by where the blow came from or by the death line). Moving Return to Castle Wolfenstein onto it is M77fz.
