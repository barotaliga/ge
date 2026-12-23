Status: done
Milestone: **Lamps that glow, and what hides the glow**: a glow laid over the picture for each lamp in view, sized by distance, that fades in and out as walls or a body's box come between it and the eye, with a limit on how many are weighed a frame
Exit: it lives in `engine/render` with its test and lab; the games already in use it or name why not; Return to Castle Wolfenstein's module keeps only its numbers and names
Labs: `gpu-glows` (a lamp seen, behind a wall, behind a body, fading, through a scope, a searchlight)

**Why (2026-12-22).** Nothing in it is one game's; the older games' torches and lights could have it as a modern look.

**Built 2026-12-23.** `engine/render/glows.hpp` (`docs/rendering.md` § Lamp glows), over the sprites
pass, whose draws may now lie on top of everything and clear of the haze. It was built from the clean
room's answers alone (`docs/clean-room/lamp-glows/`); nothing of the module that had it was read.

**The games.** Each one's client is under the GPL, so connecting it is a session of that licence:
Return to Castle Wolfenstein draws its lamps through it (row M77fk, done), Quake, Quake II and
Quake III Arena had it for a day and are without it on the owner's word (row M77fo).

**The pictures.** `gpu-glows` draws a street of its own, as the engine's labs of light do: the engine
can read no game's map. M77fk pictured it on real maps.
