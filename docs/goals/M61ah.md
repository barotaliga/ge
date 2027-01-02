Status: done
Milestone: **A low stage, runs of pictures and the melt**: a game drawn at its own small size, pictures that move in its own ticks, and the screen running down into the next
Exit: The lab draws a 2D scene at 320 by 200 shown four to three and at two other sizes with even pixels, plays runs of pictures at 35 and 60 ticks a second to the exact frame, and melts one screen into another; each equal to its CPU twin
Labs: `gpu-low-stage`
Phase: 1.5

Asked for by the owner on 2027-01-02: what another game needs goes in the engine, and sprite drawing is the
engine's. The games it is for are a sprite shooter in rooms (Doom, later Duke Nukem 3D) and an original
2D game. This file says all there is to build; the thread opens no game's source, no GPL directory of this tree
and not the game's ledger in `porting/`.

Look first at what is there (`make find Q="low resolution"`, the classic video modes, `engine/movie`'s
transitions, `kits/bsp/anim.hpp` for the idea of a sequence; that kit is GPL, so only its public doc line).

- **The low stage**: the whole frame, world and 2D, drawn at a set number of pixels and shown enlarged without
  smoothing, with a pixel's shape handed in (square, or taller than wide as old monitors showed it), whole
  multiples when asked, and columns doubled when asked.
- **Runs of pictures**: a run is a list of frames, each held a number of ticks, that loops, stops or goes on to
  another run; the picture at a tick is a pure function. Several places may share one run in step. For
  walls, floors, sprites, a held weapon and a 2D game's figures. What a frame sets off in the rules is not in it.
- **The melt**: a screen change in which the old picture runs down in strips, each with its own start, over the new
  one. Strip width, starts and speed are handed in. It stands with the engine's other ways from
  one screen to the next, so films and menus have it too.

- **Written in:** engine; the thread works under MPL-2.0.
- **Starts after:** M61ag.
- **Can run beside:** M61d to M61g, M61ai, M61ak.

Done: `render/low_stage.hpp`, `loop/picture_run.hpp`, `ui/melt.hpp`, and `with melt` between a film's
scenes. docs/rendering.md § A low stage.
