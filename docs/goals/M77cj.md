Status: done
Milestone: **Return to Castle Wolfenstein's own programs and ours play together**: our client on the original's server and its client on ours, on every multiplayer map, through whole rounds, votes, map changes, watching, lost packets and lost connections, and each program's recordings in the other
Exit: `se-rtcw-interop` joins the original's server and ours on all eight maps by one script and says where the two differ; the original's client plays the same on our server; every fault found is fixed or listed here
Labs: `se-rtcw-interop`

**Built (2026-12-22).** `games/shooters_edge/games/rtcw/labs/se_rtcw_interop_lab.cpp`: up to a handful of
our own clients play a script (a time, a player, a word a line) on a server named by `--server`, and
the transcript lists what each was told and where he stood. The same script on the original's server
and on ours is compared line by line. Without a server it says so and counts nothing.

Checked both ways, with the original's dedicated server and client run headless:

- All eight multiplayer maps joined and played, our client on the original's server and its client
  on ours; whole rounds won by their objectives on the seven maps that have them.
- Votes (each kind passed, failed and refused), map changes from a vote and from the console, sides
  swapped, a round restarted; charges planted, armed and defused; airstrikes; the medic's and the
  lieutenant's packs and the syringe; watching, and the player watched dying or leaving.
- A line that loses 8 to 15 packets in 100, or is late by 80 ms, or sends some twice; a client that
  leaves, one that goes silent, both coming back.
- A recording made by our client plays in the original, and one made by the original's client on our
  server plays in ours.

Fixed on the way: an objective blown up by its ground tells the map's script, so its round is won;
a second line sent within a second waits (joining a side and spawning do not); a server's kind of
match follows what the map is made for; doors, buttons and hurting ground are heard in a match; a
vote for the next map with none set starts the level again; a medic's or lieutenant's first pack
scores; another player stands for everyone where he is drawn, so our own steps against him are
foreseen; one who watches stays with a player who falls; a waiting player's clock runs on.

Left, each a row of its own: M77du (what a match's server still lacks), M77dv (the kit's), M77dw (the
script player for every game on the kit).
