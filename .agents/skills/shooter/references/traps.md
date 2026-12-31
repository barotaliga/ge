# The shooter's games: what cost a round, by subject

Folded from the skill's 142 lessons on 2026-12-27. Read the section you are about to work in. File names
inside a game's folder are examples: a new game meets the same trap in its own.

## The move

- Run each recorded command from the RECORDED state before it: each gap then stands out alone, and is most
  often one quirk of the original that one switch, off by default, closes.
- A knob that replaces a DOUBLE constant stays a double. A formula lifted for two games takes each game's
  own intermediate values in (a box's middle), since they differ in the last bit.
- Before debugging the move, find where the player IS: the wrong scene, a ceiling, a built-in map
  (`arena` is the built-in one; name a lab's map something else). Draw the path from above first.
- A brush trace stops 1/32 short of every plane: a plane met twice must push the velocity off it. A box
  touching a plane counts as inside: a player rests at 24.125 over a floor, exactly on a box's top.
- A borrowed trace rule may leave the box touching its wall, and the next trace starts solid: the body steps
  out before and after its move (`leave_solid`, `shake_free`). Prove it by 30 s of running on several real
  maps with curves, not in a hall.
- A borrowed physics is numbers AND rules (a jump that adds to a rise or sets it, a landing pause, the
  water's pull). Each rule becomes a switch with the game's own value the default.
- A later game's one changed rule is a switch its set reads (`kCollide*`), never a new set.
- Jump height hides in the air step (a ledge climbed while rising): sweep take-off points.
- A command longer than 50 ms runs in halves: a test that counts calls keeps under it.
- Not the originals' memory but their recordings settle a loose line of a specification.
- Backing into the teleporter you left is a trick players use: hold nobody back.

## Clocks

- The server starts at 1.0 s; a host tick is 13 ms, 77 a second, not a rules frame (100 ms in Quake II: 8
  ticks). A runner keeps its own host clock, adding the tick each call, with a small slack.
- A hand steps ONCE a rules frame, whoever steps it first; a release is seen a rules frame later.
- A gun fired late counts its next shot from when it was due, or it loses 4 shots in 100.
- What the rules send at their own rate (a sway, a weapon's frame, a stride) is drawn between two sent
  values. Everything placed from the local player takes the EYE's place, not the server's newest.

## Rules behind the runner

- **Ask the runner, not its type**: what the window needs goes into `RulesWorld` or a call or trait on
  `RunnerCalls` with a null default. A `q2_of(rules)` outside the server is a leak.
- A second runner sizes and mirrors the shared pool (`sv.edicts`, `sv.clients`) after every call.
- **Turning a player**: rules that add delta angles tell the turn once, and spend it once the client's
  view comes back (within a 256th of a turn). A view the server turned for a shot is put back after. Compare
  a forced view with a tolerance above the wire's rounding.
- **Two servers of one game** (the runner of labs, the served match): register a rule's setting where both
  read it, and prove it on a match served, joined and predicted.
- **A setting the move reads** goes to the client too, and into the prediction. Changed during a map it has
  three holders: the rules, the tracer, each client. Prove by the prediction's misses, on a link with delay.
- **Fields live on one side**: place, speed and health are the loop's (`sv.edicts[e]`), items and
  ammunition the program's. A field the loop starts to read joins the mirror in the same change.
- A solid the server sends must be clipped by the prediction. A brush solid may name no brush model: go
  through `traced_by_brush`.
- A rewind is proven on one who MOVES, with acknowledgements kept under the number the client read.
- A map change that waits (a fetch) is re-entered every frame: keep the waiting map, clear repeats.
- A new game on new settings sets `new_game`, or the running campaign keeps the old ones.
- A dedicated server seats a player again on every level: take the seat over, never rebuild the player.
- A warm-up ends in a restart of the map, never in zeroed scores.
- An engine's limits: a hosted library's error jumps past destructors; nothing may be alive in that frame.

## Blows and shots

- A shot's pellets are one blow on a body in some games and one each in others, and a body the first ones
  kill stays in the way of the rest. A missile's points of push ride the blow and the entity.
- A set of rules worn from another game is asked only when it is not the game's own, so no digest moves.
- Fire at a wall with a turned aim too: Quake II cuts a bullet's aim to whole degrees, toward zero. Take a
  missile's line back to its start. A shot can launch and hit in the same frame.
- An event that names its point twice has no line: check its length. A face is sought in the leaf SHORT of
  the point: pass the point told.
- A monster's flash is not always a gun; its attack reaches the window only as a named line you send.

## Arsenals and items worn from another game

- Rows with whose game they are, never a flag: an enum from the first (`SqArsenal`), and a range, never "to
  the end". Grep every table sized by the weapon and shot counts in the same change. Masks past 32 rows.
- What differs in a rule travels as one more word of the row, absent for the game's own.
- A game whose move holds the weapon's clock takes a small clock table; the rules keep the rows.
- Set each kind of ammunition within its limit before testing amounts, and keep the sum of kinds in mind.
- A frame written by the shared rules (`weaponframe` 0) may be out of sight in another game's hand.
- Another game's class on a map needs its class, its place in the spawn list and its game's numbers. An item
  worn from a role table: each non-symmetric pair gets a role of its own.
- Another game's figure plays by its frames' NAMES (stem, then the n-th run); every whole picture of its own
  palette is painted through it.
- A held model's first frame is not always its rest: find the muzzle on the idle frame, and aim the hand
  again after changing its frame. A clip may hold several takes.
- The window's lists of models and sounds are the pool's: rename in place after every lookup by name.

## Monsters and maps' machines

- Fire patterns, pains and poses are DATA (`roster::Attack`, the pain table). A pack's monster on a base body
  names it (`Kind::like`) and every lookup asks `looks_like`. A boss that chooses its frames has its own file.
- Added rows go after the old ones, so indices and goldens hold.
- A noise is a place, not an enemy. An id of `-2 - entity` is not a player's slot: test `>= 0`.
- Items drop at the second frame, through the movers. A push moves what is in the mover's BRUSH, not its box.
- A mover's start writes its direction: keep a third place elsewhere. A team's parts move and undo together.
- A map's world box can be a sham: size grids from its faces, with a cap.
- A rule in the map's entities or `serverflags` reaches every program, ours and the pack's.

## Saves and recordings

- A save holds the running state whole (lists, string stores, links, the generator) and is checked by playing
  on beside the original run, digest by digest. The client's sequence is restored too.
- A reader is proved on REAL files to the last byte; nothing branches on an extension; formats are told by
  their first bytes. A signon reads as a frame of its own.
- A frame's news (sounds, prints, effects) is emptied by the next read: gather it while stepping, drain once a
  draw; a draw that read no frame throws nothing.
- Smooth from a COPY; the reader's state is what the next delta is read against.
- A converted file needs its own baselines: look at a picture, numbers match with players missing.
- Deaths have no event in the classic wire: the obituary templates are read back. A missile names no owner.

## The window

- **One setting, both paths**: a map played here and a watched stream are drawn by two paths; carry the value in
  `ViewState` and share the drawing.
- `client/window/main.cpp` sits at its line cap: a feature goes in its own file, main keeps a call.
- Loads run beside the frames (`map_load.hpp`); a figure's rig is worked out on its own thread. Views into a
  pack's bytes die with it: open the new folder, let go of the world, then move it in, in place.
- The window's campaign runs the PACK's program: what remix asks of the campaign goes through
  `remix_campaign`, and is tried in the real window (`window-recipes`) when a lab passes and the player
  still sees the fault.
- Hide the game's own only when ours is really drawn, and give it back when not.
- A header every net client reads names no GPU type. `SE_GAMES=<one>` builds the shared client without the
  others' `defs/`: ask the module's row.
- A server names WHO it bent an aim onto, the client turns. An aid to the input lives in the client.
- Words a server prints are templates in the profile. A new player's word may be the protocol's (`drop`).

## Labs of a match

- A lab sets what `main.cpp` sets: the palette, `FxState::book`, `models`, wide brush models, the picture's
  settings of THAT game. A lab that disagrees with the window is checked for its options first.
- `se-client --game=<install>/baseq2`, but `se-q3-world --basedir=<install>`; without it that lab draws its own
  halls. The gun is drawn only with `--hand=1`. Give each picture of a start its own `XDG_DATA_HOME`.
- A spawn's turn is in `delta_angles`: zero it before aiming by the command; `listen_frame` sends the view.
- A map made in a test needs a `worldspawn`, its `MapSpec` kept alive, and its floor inside the bounds. Its
  format picks the rules.
- Aim a filming camera at what is DRAWN. Judge a fallen body on a real map.
- The mod's own log says who died, not a count of hooks. The arena is compiled in: a "before" is
  `ge lab before`.
- A stock client drops keys held on its command line at connect: hold them from a cfg after waits.
- To learn a corner of a game's program, run the pack's own on our host in a lab and record it.
