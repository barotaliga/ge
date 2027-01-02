Status: open
Milestone: **A map of lines and typed words**: the level from above as lines that are followed, zoomed and marked, and words typed during play
Exit: The lab draws a made-up level from above as lines, follows a player, zooms, pans, shows a grid, numbered marks and only the lines seen so far; a typed word is told once to whoever asked for it, with the characters after it
Labs: `line-map` (planned)
Priority: 25
Phase: 1.5

Asked for by the owner on 2027-01-02: what another game needs goes in the engine, and sprite drawing is the
engine's. The games it is for are a sprite shooter in rooms (Doom, later Duke Nukem 3D) and an original
2D game. This file says all there is to build; the thread opens no game's source, no GPL directory of this tree
and not the game's ledger in `porting/`.

- **The line map** in `engine/overview`: lines with a kind, a height and a seen flag, players as arrows, marks with
  numbers, a grid. Follow or pan, zoom by a rate or to the whole level. Each kind's colour and whether it shows
  are handed in, and so are the keys and the words. It draws into a box of any stage, over the view or
  alone. Seen lines are kept as one bit each, so a save can hold them.
- **Typed words** in `engine/input`: a game lists words; a word typed during play is told to it, and some ask for a set
  number of characters after it. The keys still do what they are bound to.

- **Written in:** engine; the thread works under MPL-2.0.
- **Starts after:** nothing; its first user is M61r.
- **Can run beside:** every other row.
