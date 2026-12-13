---
type: Added
title: Option pages built from a table of console-bound rows
---

`ge::ui::SettingsMenu` (`engine/ui/menu_settings.hpp`) builds a game's option pages from one table: each row shows a setting and writes it back as a console line (to the client, to the local server with `sv`, or held for the hosting page's START), runs a command with words taken from the page's other rows, or shows the keys bound to a command. Rows grey out while the console lacks what they need and light by themselves once it has it; bit rows share one number setting, mode lists keep a position, typed rows commit on enter or on leaving, `tab:` rows swap pages, and reset puts back the default keys and settings.
