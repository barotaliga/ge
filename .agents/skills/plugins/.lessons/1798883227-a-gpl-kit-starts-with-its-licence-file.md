---
title: A new GPL kit's LICENSE.md is written first, in a command of its own
date: 2027-01-02
scope: kits/sectors
concepts: [licence, new-kit, guard-hook]
---

A directory with no `LICENSE.md` counts as MPL-2.0, so in a session that has read GPL code the guard hook
blocks every write to the new kit, a command that makes the licence file and a code file together
included. Write `kits/<name>/LICENSE.md` alone, then the rest.
