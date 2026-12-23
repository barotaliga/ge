Status: open
Milestone: **Return to Castle Wolfenstein's watched match on the shared eye**: its recording opened as one player's eye through the header every game on the kit uses
Exit: `rtcw/client/rtcw_match_eyes.hpp` is its traits over `client/gen3_demo_eyes.hpp` (`Gen3DemoEyes`), its network module hands over `gen3_replay_eye` and `gen3_live_eye`, and its scoreboard line says what it is compared with (`C::Told`) where it carries more than scores
Labs: `se-rtcw-tv`

For a session of the game's own licence (GPL-3.0-or-later). `docs/goals/M77ea.md` § Built says what the
header does and what it keeps through a change of eye; `tests/rtcw_tv_node_test.cpp` holds the result.

Next: open.
