// A REPLAY FILE CUT TO A STRETCH OF ITS TIME (docs/replays.md § Merging views, `--trim`): the same
// header, its blocks from the last keyframe at or before `from_ms`, since nothing before a keyframe
// can be drawn without it, to the last chunk at or before `to_ms`, and an index and a length of its
// own. The file's time starts again at 0, so it plays as a recording begun at that keyframe.
//
// A chunk's bytes are never read: what a game writes in them about time stays as it was.
//
// ge:summary A replay file cut to a stretch of its time: from a keyframe to a moment, index anew
// ge:keywords replay trim cut trim_stream keyframe stretch common-range replay-merge shorten
// ge:skill replay
// ge:test tests/replay_trim_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace ge::replay {

// What a cut took, in the file's own time before it.
struct TrimCut {
  int64_t from_ms = 0;  // where it now starts
  int64_t to_ms = 0;    // its last chunk
};

// `file` between the two moments onto `out` (emptied first). False with the reason when it is no
// whole replay file, starts with no keyframe, or has nothing in the stretch.
bool trim_stream(std::span<const uint8_t> file, int64_t from_ms, int64_t to_ms,
                 std::vector<uint8_t>& out, TrimCut& cut, std::string& error);

}  // namespace ge::replay
