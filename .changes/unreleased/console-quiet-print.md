---
type: Added
title: A console print can go to the scrollback without a notify line
---

`Console::print_quiet` (and `ConsoleView::add_quiet`) keep a line in the console's scrollback
without showing it among the notify lines; `ViewLine::notify` tells a host's own notify feed which
lines to skip.
