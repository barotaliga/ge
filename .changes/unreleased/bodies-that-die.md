---
type: Added
title: A new ragdoll engine: bodies that die, twitch and come apart at the joints
---

`ge::ragdoll` has a body of jointed solids (`corpse.hpp`). Its muscles let go in seven ways that depend on the wound, twitch and go quiet. Hit hard it tears at its joints, with flesh and bone inside, and each piece keeps its own joints. A small marks file says what is bone, flesh, machine or a carried gun, and a human model without one gets its marks from how it moves. See `docs/ragdoll.md`.
