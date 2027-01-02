Status: done
Milestone: **Sound rules a game hands in**: how loud, which side, how many at once and which gives way, as data on the engine's channels
Exit: `engine/audio/channels.hpp` plays a staged scene under three sets of rules to numbers written down beforehand; with none handed in, older games' digests are unchanged
Labs: `samples` (widened: its `rules` scene)
Phase: 1.5

**Done**: `SoundRules` on `Channels::set_rules`, `Emit::importance`, `Emit::middle` and `wander_pitch`, all in
`engine/audio/channels.hpp`. Where a line of distance is not how a game hears, it hands in a law of its own
(`SoundRules::law`, `heard_by_ears`). `tests/audio_channels_test.cpp` holds the staged scene, and a law fitted to an
original program measured from outside gives that program's ear levels at 24 other places to within one and a half 127ths, its choice of the
sound that gives way, and its ending of a sound that falls silent. The `samples` lab's `rules` scene shows three sets. The
number of voices is the one `Channels` is made with.

Asked for by the owner on 2027-01-02: what another game needs goes in the engine, and sprite drawing is the
engine's. The games it is for are a sprite shooter in rooms (Doom, later Duke Nukem 3D) and an original
2D game. This file says all there is to build; the thread opens no game's source, no GPL directory of this tree
and not the game's ledger in `porting/`.

Widens `engine/audio/channels.hpp`, whose loudness falls in a line from the source and whose quietest voice
gives way.

- **Loudness by distance**: full within a near distance, falling to silence at a far one, and a lowest loudness that
  may hold everywhere; the law is data.
- **Sides**: how far to one side a sound may go, and the sounds that are always in the middle.
- **Which gives way**: by a sound's importance, by loudness as today, or refused when all voices matter more;
  the number of voices set by the game.
- **Pitch that wanders**: a range for each sound, the chance handed in so that a recording repeats.
- **One sound from one source**: a source's new sound ends its last; there today by entity and
  channel, so it is only tested here.

- **Written in:** engine; the thread works under MPL-2.0.
- **Starts after:** nothing; its first user is M61p.
- **Can run beside:** every other row.
