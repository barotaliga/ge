---
type: Fixed
title: secli shows a service's whole command on Windows
---

`secli service add --dry-run` shows the server's own words on every system (on Windows they were left out), and a path with a `~` in the middle, as Windows' short folder names have, is no longer shown in quotes.
