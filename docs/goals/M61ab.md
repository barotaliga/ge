Status: open
Milestone: **Every game lends its own list**: one way for weapons and items to reach another game in remix
Exit: Quake, Quake II and Quake III Arena hand over their weapons, ammunition, armour and health as rows of their own modules, as Return to Castle Wolfenstein does; the shared tables with a column a game are gone; every pair's remix plays as before and the games' digests are unchanged
Labs: `remix-grid` (planned, shared with M61a)
Priority: 25
Phase: 1.5

Asked for by the owner on 2027-01-02, who chose this way over one shared table: a new game then
describes itself once and no shared file changes. Today the three Quakes sit in shared tables of columns
(`games/shooters_edge/profiles/`), and Return to Castle Wolfenstein lends rows
(`classic/lent_things.hpp`).

- **Written in:** the classic layer, the profiles and the three modules; the thread works under GPL-2.0-or-later
  and never opens Return to Castle Wolfenstein's module.
- **Starts after:** nothing of Doom's.
- **Can run beside:** M61d to M61p. M61a starts after it.
