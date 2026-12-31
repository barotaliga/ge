// RETURN TO CASTLE WOLFENSTEIN'S ANIMATION TABLE: every character's `wolfanim.cfg` beside its
// body (`models/players/<name>/`), the named clips its animation script plays and a body model's
// frames are cut into.
//
//   classic::RtcwAnimTable table;
//   classic::read_rtcw_anim_table(text, classic::RtcwRelease::kSingle, &table, &why);
//
// - **The settings**, before the clips, any order, words without regard to case: `footsteps`
//   and a kind (`default` or `normal`, `boot`, `flesh`, `mech`, `energy`; any other refused),
//   `headoffset` and three numbers, `sex` and a word (`f...` female, `n...` neuter, else male),
//   `version` and a number, `skeletal` (the body is a skeletal model). `STARTANIMS` ends them;
//   any other word is refused. Only a version 2 table (a name at the head of each clip's line) is
//   read: no figure the game ships has another, and an older one is refused as such.
// - **A clip a line**, up to `ENDANIMS` (or the text's end): its name (lower-cased, cut to 63
//   bytes), first frame, frame count, the frames that loop, frames a second (cut to a whole
//   number; none means one), its move speed, then two optional numbers on the same line: the
//   time to blend into it (ms) and, in the single player release only, its priority (left out:
//   99 for a clip whose name starts `death`, else 0). The multiplayer release reads no priority:
//   a seventh word there starts the next clip. A line that ends before its move speed is refused.
// - **What a clip works out**: a frame's time (1000 over the rate, whole ms), the time to its
//   first frame (the same, or 40 ms for a clip whose name holds `firing`), its whole time (the
//   first frame's time, every frame's, and the blend; worked out before the `firing` change), and
//   two marks: a ladder clip (name starts `climb`) and a firing clip (name holds `firing`; the
//   script marks more). `movetypes` is left for the script to fill (rtcw_anim_script.hpp).
// - **A table that is not skeletal** counts its legs' frames from the 106th clip on as if the
//   torso's own frames (from the 48th clip) were not in the body: each such clip's first frame
//   less the gap between the 106th's and the 48th's.
// - **Head frames**: after `ENDANIMS`, a `HEADFRAMES` word starts fifteen head clips (a name, a
//   first frame, a count, a skipped number), each first frame counted from the first one's (less
//   the 130th clip's end, which a table that short does not have). Fewer than fifteen is refused.
// - **Limits**: 256 clips in the single player release, 512 in the multiplayer one.
//
// ge:summary Return to Castle Wolfenstein's animation table (wolfanim.cfg) read into clips
// ge:keywords rtcw animation-table wolfanim-cfg read_rtcw_anim_table clip skeletal footsteps
// ge:keywords headoffset sex version startanims endanims headframes frame-lerp blend priority
// ge:keywords move-speed firing-clip ladder-clip duration
// ge:skill classic morph
// ge:test tests/rtcw_anim_table_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"

namespace ge::classic {

enum class RtcwFootsteps : uint8_t { kNormal, kBoot, kFlesh, kMech, kEnergy };
enum class RtcwGender : uint8_t { kMale, kFemale, kNeuter };

inline constexpr uint32_t kRtcwClipLadder = 1u << 0;  // a clip played on a ladder
inline constexpr uint32_t kRtcwClipFiring = 1u << 1;  // a clip played as a weapon fires

inline constexpr int kRtcwHeadClips = 15;
inline constexpr size_t kRtcwClipName = 63;  // a clip's name is cut to this many bytes

constexpr int rtcw_most_clips(RtcwRelease release) {
  return release == RtcwRelease::kSingle ? 256 : 512;
}

struct RtcwClip {
  std::string name;  // lower case
  int32_t first = 0;
  int32_t frames = 0;
  int32_t loop_frames = 0;
  int32_t frame_ms = 0;    // between frames
  int32_t initial_ms = 0;  // to the first frame
  int32_t move_speed = 0;
  int32_t blend_ms = 0;  // to blend into it
  int32_t priority = 0;
  int32_t duration_ms = 0;
  uint32_t flags = 0;      // kRtcwClip*
  uint32_t movetypes = 0;  // bit n: the script plays it as movetype n (rtcw_anim_script.hpp)
};

struct RtcwHeadClip {
  int32_t first = 0;
  int32_t frames = 0;
};

struct RtcwAnimTable {
  RtcwFootsteps footsteps = RtcwFootsteps::kNormal;
  std::array<float, 3> head_offset{};
  RtcwGender gender = RtcwGender::kMale;
  bool skeletal = false;
  int32_t version = 0;
  std::vector<RtcwClip> clips;
  int32_t head_clip_count = 0;  // 0, or kRtcwHeadClips
  std::array<RtcwHeadClip, kRtcwHeadClips> head_clips{};
};

// Reads `text`; false with `why` (the line and what is wrong) on a fault.
bool read_rtcw_anim_table(std::string_view text, RtcwRelease release, RtcwAnimTable* out,
                          std::string* why);

// The index of the clip named `name` (without regard to case), or -1.
int rtcw_clip_index(const RtcwAnimTable& table, std::string_view name);

}  // namespace ge::classic
