Status: open
Milestone: **The third generation's last shared setting names**: the debug graph's height, scale and shift, the sound mixed ahead and the numbered buttons, for every game on the kit
Exit: `graphheight`, `graphscale` and `graphshift` set the graph along the bottom of the screen, `s_mixahead` is kept, and `+button1` and `+button4` are held in a joined game's moves in Quake III Arena and Return to Castle Wolfenstein alike, from `games/shooters_edge/classic/gen3_spellings`
Labs: none (`tests/classic_gen3_spellings_test.cpp`)

Found in Return to Castle Wolfenstein's window (M77j). The graph's struct has the three numbers
(`engine/hud/bottom_graph.hpp`), and nothing registers a setting for them. The numbered buttons stand in
Quake III Arena's module (`q3/client/q3_cvars_names.cpp`).
