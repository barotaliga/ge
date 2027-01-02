---
title: A value added to an engine enum needs a line in GPL switches, written by a GPL session
date: 2027-01-02
scope: engine/vfs/search.hpp, games/shooters_edge/classic/content
concepts: [licence, enum, switch, build]
---

`-Werror=switch` stops the whole build when an MPL session adds a value to an enum that GPL code
switches over (`vfs::SourceKind`). Find those files by name before the first build
(`git grep -l "SourceKind::"`), and ask a session under the GPL for the line as a patch file. The
MPL session applies it with `git apply` and never opens it; `git show` of that commit is refused.
