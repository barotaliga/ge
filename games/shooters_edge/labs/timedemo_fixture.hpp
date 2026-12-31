// THE TIMED DEMO'S FIXTURE: the halls (kits/bsp) and a recording of a walk round them, in a pack,
// for the `se-timedemo` lab when no game folder is named. The recording is Quake's, so the pack is
// written by the Quake module's labs (games/q1/labs/timedemo_fixture.cpp) and exists only in a
// build with Quake (`#if SE_BUILT_Q1` at the call). This header names no header of the module, so
// the lab that includes it stays in a build without Quake and times a built game's own demo there.
//
// ge:summary The se-timedemo lab's fixture pack (halls + a demo), built only with Quake
// ge:keywords lab se-timedemo fixture timedemo-fixture halls demo-pack
// ge:keywords single-game-build se_built_q1
// ge:skill labs shooter
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace shooters_edge::labs {

// The halls and a walk round the hall recorded in `format` (`client`, `multiview`, `match`: the
// highlight finder's four-player match, else single player), packed as pak0.pak's bytes in `out`;
// false with the reason in `error`.
bool timedemo_fixture_pack(const std::string& format, std::vector<uint8_t>& out,
                           std::string& error);

}  // namespace shooters_edge::labs
