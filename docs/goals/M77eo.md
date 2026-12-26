Status: open
Milestone: **The third generation's last shared names**: the numbered buttons, for every game on the kit
Exit: `+button1` and `+button4` are held in a joined game's moves in Quake III Arena and Return to Castle Wolfenstein alike, from `games/shooters_edge/classic/gen3_spellings`
Labs: none (`tests/classic_gen3_spellings_test.cpp`)

Found in Return to Castle Wolfenstein's window (M77j).

**The settings are left out.** The row first asked for `graphheight`, `graphscale`, `graphshift` and
`s_mixahead` too. The settings round (M119b) had dropped all four from every game: the debug graph keeps
one size, and nothing reads how far ahead sound is mixed. A config that holds them still loads. They stay
out here, so no game has a setting the others lost.

**Built (the shared half).** `add_gen3_buttons` registers `+button1` (the chat balloon) and `+button4` (the
walk), `add_gen3_button` any other by its number, and `take_gen3_buttons` gives a join's move those held
and those tapped since the last move. Quake III Arena's join reads them; its own copy is gone.

Next, in Return to Castle Wolfenstein's module (GPL-3.0): call `add_gen3_buttons` and add
`take_gen3_buttons()` to the move in `rtcw/net/rtcw_remote.cpp`, then close the row and its ledger lines.
