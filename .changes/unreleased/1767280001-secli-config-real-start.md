---
type: Added
title: secli answers about a player's config from the game's own start
---

`secli config list`, `config try` and `settings trace` ask Shooter's Edge itself, in about a second and without a
window: which configs Quake, QuakeWorld, Quake II and Quake III read and in which order, the line that set a value, and
what classic mode or a ruleset holds. `--side=server` tells each rule's real default, and `--side=hub`, `tv`, `proxy` and
`forward` list theirs. A config is not changed while the game runs. A new topic in the agents' skill explains the
config files.
