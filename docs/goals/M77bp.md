Status: done
Milestone: **A game names its start films, and the program's small names are the generation's**
Exit: `LoadOrder` (`games/shooters_edge/classic/content/load_order.hpp`) holds a logo film and an intro film, either empty; Return to Castle Wolfenstein's campaign opens on its intro its first time and its matches on none; `com_introplayed`, `cl_freezeDemo` and `logfile` come with `add_gen3_spellings`
Labs: none (`tests/shooters_edge_install_configs_test.cpp`, `tests/classic_gen3_spellings_test.cpp`)

**Built (2026-12-22).** Before, Return to Castle Wolfenstein's load order asked for Quake III
Arena's two films, which its packs do not hold.

Next: none.
