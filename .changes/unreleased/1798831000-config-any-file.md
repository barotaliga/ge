---
type: Added
title: secli reads and changes values in any config file
---

`secli config get`, `config set` and `config remove` take `--path=<file>`, a player's config or a server's: one value, or many at once with `--from=<file>` or from the standard input (`--from=-`). `--dry-run` shows each value as it is and as it would be. All of it is written or none, only the lines you name change, and `config restore` puts the file back. A line for one game (`q2:timelimit`, or one inside `scope q2 { }`) is read and changed as that game's, never by the plain name.

`q2:timelimit 20` in a config or the console is now the same as `timelimit 20` inside `scope q2 { }`. `config try` no longer lists another game's lines as without effect, and `settings set` says which of one game's own lines it took out.
