---
type: Added
title: "A game CLI's rcon takes its password from a file (--password-file=) and says when a command worked and printed nothing"
---
The password no longer has to stand on the command line, where a process list and the shell's history
keep it: the file's first line is used. A command that worked without printing anything answered with
a blank line; it now says that it ran.
