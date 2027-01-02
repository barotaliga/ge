# Movement: each game's player move, prediction and the aids

How a player moves: each classic game's own move, bit for bit; the arena move every shooter can
pick; the client's prediction of its own moves and of other players; the feel a server tells its
clients; and the aids that make a game's hard moves reachable (the easy jump, the blast-jump
helper). The player meets it every step; remix meets it as "this game played with that game's
move". The move's knobs for any genre are `docs/movement.md`.

## Shared

| Layer | File | What it gives |
| --- | --- | --- |
| Engine | `kits/move/` | The mover for any genre: knobs and presets (`classic_arena`, `strafe_arena`, ...), the step over a trace callback (`docs/movement.md`) |
| Kit | `kits/gen1/step.hpp`, `fit.hpp`, `level.hpp` | The move of the first engine generation, in whole numbers at a tic of its own: bodies as squares on the map's own lines, steps of 24, the slide, falling |
| Shooter kit | `genres/shooter/pmove.hpp`, `framemove.hpp`, `slide.hpp`, `vec.hpp` | Quake's move in 32-bit floats over clip hulls, every move type; the original frame move; the slide and step |
| Shooter kit | `genres/shooter/collision.hpp`, `collision_sets.hpp`, `slide_legs.hpp` | The collision seam every body is carried over: a game's set (how a blocked slide turns, its steps, the ground under the feet, its trace's rules on brushes), the three games' sets by id and number, the slide's legs with the turning rule the set's own |
| Shooter kit | `genres/shooter/ladder.hpp` | The ladder of a version 38 map (a brush with the ladder bit): taking hold, the wish on the rungs, holding on; one rule both moves run, so Quake's move climbs Quake II's ladders in remix |
| Shooter kit | `genres/shooter/row.hpp`, `row_recording.hpp` | The classic numbers as rows of the engine's mover, held to the recordings |
| Shooter kit | `genres/shooter/settings.hpp` | The move's and the loop's server settings by name (`sv_playermove`, the `pm_` switches), ranges, server info |
| Shooter kit | `genres/shooter/usercmd.hpp`, `client.hpp` | The client's commands (rate, msec carry, key shares, the angle grid); the server's speed check on them |
| Shooter kit | `genres/shooter/predict.hpp` | The client's prediction: the protocol's player state, replayed commands, error smoothing, other players run forward |
| Shooter kit | `genres/shooter/mouse_feel.hpp`, `controls.hpp` | The mouse's feel (`m_filter`, `m_accel`, raw input); the move buttons and mouse look |
| Shooter kit | `genres/shooter/speedjump_assist.hpp`, `rjump_assist.hpp`, `circle_jump.hpp` | The easy jump, the blast-jump helper, the circle jump |
| Shooter kit | `genres/shooter/recording.hpp`, `frame_recording.hpp`, `toss_recording.hpp` | The recorded moves the goldens hold every move to |
| Classic plugin | `games/shooters_edge/games/q2/defs/q2_move.hpp` | Quake II's move: packed integer state over brushes, its own rules (`Q2Feel`: top speed, friction, air acceleration, swim, landing pause, air step) |
| Classic plugin | `games/shooters_edge/games/q3/defs/q3_move.hpp`, `q3_move_step.hpp` | Quake III Arena's move: float state over a world callback, a body half and a collision half that meet at one header, the weapon's clock and the move's events in it; commands cut into steps of at most 66 ms (or a fixed length) |
| Classic plugin | `games/shooters_edge/games/q3/defs/q3_move_scenarios.hpp` | Its recorded scenarios: the course, the scripts, the recording a stepper writes |
| Classic plugin | `games/shooters_edge/classic/predict_original.hpp`, `q2_view.hpp` | The client's prediction on the original move; Quake II's view by the server (bob, run tilt, kicks) |
| Engine | `engine/camera/first_person.hpp` | View height, step smoothing, bob, strafe roll, kick, landing dip |
| Shell | `games/shooters_edge/games/q2/net/q2_predict.hpp` | The player's own moves predicted ahead of a Quake II server, over its brushes and movers |
| Shell | `games/shooters_edge/server/rjump_rules.hpp` | The blast-jump helper on a server: `sv_rjump`, the grant |

## Each game's

| | Quake | Quake II | Quake III Arena | Next: the sector family |
| --- | --- | --- | --- | --- |
| Move | `pmove.hpp` (floats, hulls, split commands) | `q2_move.hpp` (integers in eighths, brushes, never split) | `q3_move.hpp` (floats, a world callback, split at 66 ms, velocity rounded each command) | `kits/gen1/step.hpp` (whole numbers, squares on the map's lines), its push and friction its own; plus the converted map played by Quake's move |
| Prediction | `predict.hpp` | `q2_predict.hpp`, bit for bit on our server | its own | its own |
| View | the engine's camera (`v_bob` and kin) | its rules' view (`q2_view.hpp`), eased between 10 Hz frames | its own client half | its own bob |
| Settings | `sv_` and `pm_` (`settings.hpp`) | gravity and air acceleration only, plus ours by `move-feel` | its own | none but ours |

## Adding a game

1. The move's facts are written step by step (each rule and its precision) under
   `porting/shooters-edge/`, read from the game's source: the move lands in a GPL directory, so a
   GPL game's is read directly (`README.md` § Who reads the source). Recordings of the stock
   program are the black-box truth; where the game's move can be compiled as a module, run THAT
   on our module VM over our own world and record it (Quake III Arena's golden was made so: the
   working area's `q3-move`).
2. The move as a pure, allocation-free function over a world callback, beside `q2_move.hpp` in
   `games/shooters_edge/classic`, held to its own bits by a golden.
3. It runs over `MoveWorld` (`maps.md`), so it plays on every map family: the remix slot for the move.
4. Its prediction for a joined server; on our server, the other players' states and moves sent
   by an extension bit (`other-moves`) so they run forward.
5. The aids: the easy jump and the blast-jump helper run their commands through the game's move;
   the share a server allows travels by an extension bit (`speedjump-share`).
6. A per-client move feel goes only to clients that announced the `move-feel` bit; a stock client
   given it would mispredict.
7. Its collision as a set of its own beside the three (`collision_sets.hpp`: the turning rule, the
   steps, the ground check, the trace's rules), and its body's feel as a record the other games'
   numbers fit, so `cr_physics` carries it each way; a row for each pairing in
   `profiles/remix_arsenal.hpp` and the pairing test.

## Brought and left behind

| Benefit, now every game's | From | Layer |
| --- | --- | --- |
| Client prediction of the own player | Quake's later protocol | `predict.hpp`; Quake II's own `q2_predict.hpp` |
| Other players run forward to now | Quake's later clients | `other-moves` bit, both games |
| The easy jump and the blast-jump helper | ours, on Quake's move | the kit; Quake II's air law too (`cl_speedjump`) |
| The landing dip | Quake II's fall kick | `engine/camera` (`v_landdip`, 0 in Quake) |
| Any move on any map | ours | `sv_playermove`, one trace |
| Any game's collision under any body | ours | the collision set a server names (`pm_collision`, `sv_physics`); remix's `cr_physics` swaps it with the rest of the physics |
| Ladders climbed by every move on a map that has them | Quake II's move | `ladder.hpp`: Quake's move on Quake II's maps (remix) takes hold too; a map of Quake's family has none, so Quake's feel there is untouched |

| Drawback left behind | How |
| --- | --- |
| Other players seen where the last 10 Hz frame had them | moves sent between frames and run forward: 10.6 units off a circling runner against 17.1 |
| A server's own move mispredicted by its clients | the feel told (`move-feel`): no corrections where a stock move corrects 2.9 units |
| Hard moves out of reach of new players | the aids, granted per player by an admin or a vote |

Not a drawback: a game's own numbers. A move told another game's numbers feels like that game only
with ALL of them, the landing pause too; the move is never "improved". The same holds for the
rules round the numbers: a body that wears another game's physics needs that game's jump (set, or
added to a rise), its landing pause and its pull in water as switches of its own, which a table of
speeds never shows. Run every pairing of body and physics side by side (`se-remix-physics`) when a
game joins: the line that leaves the others names the missing rule.

## Gaps

- Quake's move on a 38 map for the bots (M18v2c); Quake III Arena's move over its own maps' trace and its prediction.

## Labs and tests

`pmove`, `q3-move`, `move-strafe`, `move-trace`, `se-moves`, `se-hop`, `se-rj`, `se-remix-physics`;
`tests/classic_q2_move_test.cpp`, `tests/classic_q3_move_test.cpp`,
`tests/shooter_ladder_test.cpp`.

## Lessons

- A setting that replaces a constant keeps the constant's arithmetic, or the goldens move.
- The stair double jump lives in the air's slide, not the jump.
- Quake's move on a map of brushes: the brush trace stops 1/32 short of a plane, so a slide meets
  the same plane again at no distance; it pushes off it by its normal (on brushes only), or a
  player sticks on a sloped face (q2dm3's ladders).
- A per-client feel only to clients that understand it (an extension bit), or stock clients
  mispredict.
- A move that rounds its velocity after every command (Quake III Arena's) feels different at each
  command length: jump height and strafe gain both move. Record scenarios at several lengths, and
  never "fix" the rounding.
- A recording made by our own move only says the move agrees with itself. Make the table with the
  game's own code where it can be run, and chart the scenarios too: two sides can agree bit for
  bit on a test world whose ramp neither of them ever touched.
