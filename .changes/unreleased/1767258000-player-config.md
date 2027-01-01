---
type: Added
title: An agent can set up your config, and say why a setting is as it is
---

`secli` finds a setting by what it does (`settings search`), says every line that set it and which one counts (`settings trace`), shows the active config, and tells what another would change before you load it (`config show`, `config try`). Keys, aliases and settings are changed one line at a time, with your comments kept and a backup of every change (`config restore`). `secli install-skills` now brings a skill for it, so your agent can do it for you. In the console, `cfg_trace` also says when a setting has no effect and why.
