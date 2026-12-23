---
title: A lifted feature is off by default, and lifting it gives no other game a setting
date: 2026-12-23
scope: engine/server, games/shooters_edge/classic, kits/gen3
concepts: [lift, setting, default-off, opt-in, expose]
---

The owner's standing rule: what one game's feature leaves in the engine, a kit or the classic layer
is code any game may use, not a feature every game now has. Its behaviour sits behind a value that is
off unless a game or an operator sets it, and each game decides whether to register a setting for it
at all. Shared rule tables (`kTalkRules`) are therefore added by a game's own list, never by the
layer that holds the rule; a test holds the default to today's behaviour.
