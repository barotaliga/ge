Status: done
Milestone: **Closer to the originals: how Quake II's monsters aim, and who dies at a Quake teleporter's exit**: three things our games did otherwise than the originals, staged in both
Exit: Quake II's monsters spread their bullets, pellets and bolts about an aim cut to whole degrees, at home and lent; in our campaign rules (what a remixed Quake campaign plays by) a named teleporter keeps its monsters until it is used and the exit kills whom Quake's kills; e1m2's ogres walk off at once as in Quake, by the pack's rules and ours
Labs: `se-original` (`--rules=own`), `gun-range-q2`

**Quake II's monsters.** A bullet, a pellet or a soldier's bolt is spread about the way to its foe cut to
whole degrees toward level and due east, as the players' are (M77er): `spread` in
`games/q2/defs/q2_monster_attacks.hpp`, so it holds in Quake II, in Quake's campaign and in Return to Castle
Wolfenstein's. The gunner's grenades go level the way it faces, not up at its foe; Ground Zero's fans its
four out to its right. A thrown grenade keeps its true aim: ten thrown in the original at yaw 134.7 left at
134.6 in the mean, two past what a cut aim could give, so the cut M77er gave the players' grenades is gone.
Only the loft and the scatter are taken about the cut aim.

**The exit of a Quake teleporter.** Staged in the original on e1m6 and e1m7: a flyer sent onto the player
bursts and he lives; two shamblers sent to one place at once both die. By the pack's own program ours did
so already. Our campaign rules, which a remixed campaign plays by, killed the player, spared the second
shambler, threw a monster out at 300 units a second, and sent the monsters waiting in a named teleporter at
the start of the map instead of when it is used. They follow Quake now, with its flash at both ends, its
five sounds and the hum. Held by `tests/shooters_edge_campaign_teleport_test.cpp`.

**e1m2's ogres.** They walk off at once by the pack's program, to within 2 units of the original's place
after 6 s. By our campaign rules they walked too, but evenly at 20 units a second for the original's 27:
every kind of Quake's monsters took one step a frame. Each of the 13 kinds' strides was measured in the
original, frame by frame, on 122 stagings, and stands in the roster (`games/q1/defs/q1_monster_kinds.hpp`: a hound
bounds 16 to 64 units a frame, 32.7 in the mean, where ours ran 18). Quake's campaign moves them by it;
Quake II's rules and Return to Castle Wolfenstein's, which move a body evenly, take the mean.
`classic-compare` with `--rules=own` on e1m2, e1m3, e1m4, e1m6, e1m7, e2m5, e3m3 and e4m3 at skill 1: every
monster is in both, and after 5 to 8 s nearly all stand within 20 units of the original's (60 at most).

**Quake II's lasers for who joins or watches.** They were drawn only in a game played on the same machine.
`scene_lasers` now reads a stream's entities too, so a joined server, a recording, TV and the web viewer
show them. Our server also sent every laser with its far end where it starts, after its first frame, to
the original's clients as to ours: the classic frame keeps a beam's end now, and the native rows carry it
(`kNativeVersion` 8). Recordings our servers made before this hold no far end, so their lasers stay unseen.
Held by `tests/shooters_edge_q2_wire_test.cpp` and `tests/shooters_edge_q2_net_ours_test.cpp`.
Beside the original on base3 (its own recording played by ours) they were also a pale, wavy thread, in a
game played here too: `laser_look` draws the original's straight band in the laser's colour now. At
`r_quality 0` it is still our glowing band, not the original's flat see-through one to the pixel.
