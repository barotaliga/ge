---
type: Added
title: secli host send reaches a hosting window
---

`secli host send <port> <line>` now reaches a window that `secli host` started, as well as a dedicated server. The window runs each line as if typed on its console (`-commands <file>`), so an agent can change a setting while the game runs and read the answer with `secli logs listen-<port>`.
