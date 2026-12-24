Status: open
Milestone: **Quake III Arena's one-off sounds carry as far as in the original**: shots, steps, doors and voices whole within 80 units and gone at 1330, as its loops are (M77gq)
Exit: a shot measured at several distances in the original and here gives the same curve; no other game changes
Labs: `se-drawn-sounds`

`DemoSounds::start` (`games/shooters_edge/client/demo_sound.cpp`) hands the channels a fall-off from the ear out
(attenuation 1: gone at 1000 units). The channels have no distance within which a sound is whole, so this
is either an engine part (`engine/audio/channels.hpp`, a session that reads no GPL source) with the game's
numbers from its adapter, or the loudness worked out in the playback each frame.
