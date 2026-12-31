Status: done
Milestone: **Two programs' keys in one window**: a game whose multiplayer program ships default keys of its own has them beside the single player's
Exit: a key the single player program's default.cfg leaves free is bound as the multiplayer program's says, as one of the game's defaults (a key both use keeps the single player's; no other line of the second file runs; none of it is saved as the player's choice)
Labs: none (`tests/shooters_edge_install_configs_test.cpp`)

**Built (2026-12-22).** `run_second_program_keys` (`client/content/install_configs.cpp`) reads default.cfg by
the load order of the game's other program (`two_programs`, `classic/content/load_order.hpp`) right
after the game's own has run.

Next: nothing open.
