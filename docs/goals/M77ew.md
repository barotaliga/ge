Status: done
Milestone: **Return to Castle Wolfenstein's watched match on the shared eye**: its recording opened as one player's eye through the header every game on the kit uses
Exit: `games/rtcw/client/rtcw_match_eyes.hpp` is its traits over `client/demos/gen3_demo_eyes.hpp` (`Gen3DemoEyes`), its network module hands over `gen3_replay_eye` and `gen3_live_eye`, and its scoreboard line says what it is compared with (`C::Told`) where it carries more than scores
Labs: `se-rtcw-tv`

**Built (2026-12-23).** `games/rtcw/client/rtcw_match_eyes.hpp` is the traits: the server's stream behind a
playback (`rtcw_match_stream`). `games/rtcw/net/rtcw_tv_eye.cpp` hands over the two makers. The board an eye
is told is compared whole (`RtcwTvEye::Told`), so it is told again when what somebody carries changes
too. A change of player now keeps the keys and a demo series, and is refused, with the eye staying,
when that player has left.
