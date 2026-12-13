---
type: Added
title: Config and controls menu pages in the engine
---

`ge::ui::ConfigPages` (`engine/ui/menu_config_pages.hpp`) lists a game's saved `.cfg` files, runs the chosen one with `exec` and writes the settings under a typed name with `writeconfig`, dimming both entries while a level runs. `ge::ui::ControlsPage` (`engine/ui/menu_controls.hpp`) shows each of a game's moves with the keys bound to it, split into tab pages, and binds or clears keys through the console. `Menu::pages()` and `swap_to_tab` come with them.
