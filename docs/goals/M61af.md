Status: done
Milestone: **Sprites with sides**: pictures in the world seen from up to sixteen sides, recoloured, shadowed, or held in front of the eye
Exit: `engine/render/sprites.hpp` draws a made-up figure from every side with its mirrors, in four recolourings, as a shadow, and as a layer in front of the view; the lab shows each and its cost for 1,000 sprites; the five ways sprites are stood today draw the same bytes as before
Labs: `gpu-sprites` (widened)
Phase: 1.5

Asked for by the owner on 2027-01-02: what another game needs goes in the engine, and sprite drawing is the
engine's. The games it is for are a sprite shooter in rooms (Doom, later Duke Nukem 3D) and an original
2D game. This file says all there is to build; the thread opens no game's source, no GPL directory of this tree
and not the game's ledger in `porting/`.

Widens the sprite pass that is there; nothing is written beside it.

- **Sides.** A frame is one picture for every side, or a set of 1, 4, 8 or 16 round the figure; a side may be
  another side's picture mirrored, with its origin mirrored too. A pure function picks the side from the
  figure's heading and the way to the eye, with the turn at which one side gives way to the next handed in.
  It is tested without a GPU.
- **The set** (frames, sides, mirrors, origins) is plain data that any reader of a game's files fills, and a
  check tells which frame lacks which side.
- **More pictures than one atlas.** A whole game has over a thousand; the atlas takes pages.
- **Recolouring.** A draw may name a table that maps palette numbers to others (a team's colour). It works
  with the palette pictures of M61ag; until then on the CPU when the pictures are packed.
- **The shadow look.** A figure drawn as a dark, unsteady disturbance of the picture behind it, in its own
  outline. Where each pixel looks, how much it darkens and how it changes from frame to frame are
  handed in as data. Sprites behind it show through it.
- **The order.** Far to near where sprites overlap without depth, equal ones in the order given.
- **A layer before the eye.** Flat pictures in the view at a place in the low stage's own pixels (M61ah) or
  the screen's: a held weapon and its flash, each with its own light, recolouring and shadow look. The same
  call serves a 2D game's figures with no world behind them.

Left open for later games: pictures lying on walls and floors with sides, and a figure scaled by its own
width and height. M61c adds the sprite's own shadow and light to this.

- **Written in:** engine; the thread works under MPL-2.0.
- **Starts after:** nothing.
- **Can run beside:** M61d to M61g, M61ai, M61ak.

Done: `engine/render/sprites.hpp` and `engine/render/sprite_set.hpp` (`docs/rendering.md` § Sprites with
sides). The older shots of `gpu-sprites`, `gpu-glows` and `gpu-thrown-fire` are the same bytes as before.
