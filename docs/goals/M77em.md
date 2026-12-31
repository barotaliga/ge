Status: done
Milestone: **A light says how hard it falls on walls and on bodies**: a moving light carries how many times over it is laid on the world, apart from what it gives a model, so a storm's light can bleach a wall and leave the body in it as it was
Exit: `MovingLight` (`kits/bsp/app`) has the count and draws one light for it; Return to Castle Wolfenstein's module drops its repeated lights (`RtcwTrailLight::again`); no picture of the other games changes
Labs: the digests of the kit's picture labs; se-rtcw-level at a charged loper, before and after

**Why (2026-12-22).** The module now adds such a light twice at the end of the frame's list, which
costs a second of the frame's 32 lights. One field would cost none, and lets any game make lightning,
an explosion or a boss's glow harsher on the room than on whoever stands in it.

The behaviour is built in `games/shooters_edge/games/rtcw/client`, which is GPL-3.0-or-later. A session that
has not read that directory builds it anew from this row and the clean room's answers (`lift`).

**Done (2026-12-23).** `MovingLight::times`: a light is laid on the map's surfaces that many times,
one draw each, and is one of the frame's lights and once on a body whatever it says. The picture is the
repeated light's to the byte (`tests/bsp_cast_shadows_test.cpp`), and at its default, 1, every
other picture is as it was. Return to Castle Wolfenstein's module moving onto it, with the loper's
before and after, is row M77ff (that directory is another licence's).
