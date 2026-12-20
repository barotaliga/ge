// Reads a figure's animation table (rtcw_anim_table.hpp).
//
// voice: agent (a figure file's faults: whoever writes or checks the file reads them in the
// log and the labs; docs/architecture.md § Player text).
//
// ge:summary Reads Return to Castle Wolfenstein's animation table (wolfanim.cfg) into clips
// ge:keywords rtcw animation-table wolfanim-cfg read_rtcw_anim_table clip
// ge:skill classic morph
// ge:test tests/rtcw_anim_table_test.cpp
#include "shooters_edge/rtcw/defs/rtcw_anim_table.hpp"

#include <charconv>
#include <string>

#include "shooters_edge/rtcw/defs/rtcw_anim_words.hpp"

namespace ge::classic {

namespace {

using rtcw_anim::same;
using rtcw_anim::whole;
using rtcw_anim::Words;

// The legs' frames of a table that is not skeletal are counted from this clip on, less the torso's
// own frames from kTorsoFirst on (the clips' order in the table the game was built with).
constexpr size_t kLegsFirst = 105;
constexpr size_t kTorsoFirst = 47;
constexpr size_t kLastFixedClip = 129;  // the head frames are counted past this clip's end

// A number as the game reads a decimal: what parses of it, else 0.
double decimal(std::string_view s) {
  size_t i = 0;
  while (i < s.size() && (s[i] == ' ' || (s[i] >= '\t' && s[i] <= '\r'))) ++i;
  if (i < s.size() && s[i] == '+') ++i;
  double v = 0;
  std::from_chars(s.data() + i, s.data() + s.size(), v);
  return v;
}

bool fail(std::string* why, const Words& w, const std::string& what) {
  if (why) *why = "line " + std::to_string(w.line()) + ": " + what;
  return false;
}

}  // namespace

int rtcw_clip_index(const RtcwAnimTable& table, std::string_view name) {
  for (size_t i = 0; i < table.clips.size(); ++i)
    if (same(table.clips[i].name, name)) return int(i);
  return -1;
}

bool read_rtcw_anim_table(std::string_view text, RtcwRelease release, RtcwAnimTable* out,
                          std::string* why) {
  RtcwAnimTable t;
  Words w(text);
  for (;;) {
    const std::string_view word = w.word();
    if (word.empty()) break;
    if (same(word, "footsteps")) {
      const std::string_view kind = w.word();
      if (kind.empty()) break;
      if (same(kind, "default") || same(kind, "normal")) {
        t.footsteps = RtcwFootsteps::kNormal;
      } else if (same(kind, "boot")) {
        t.footsteps = RtcwFootsteps::kBoot;
      } else if (same(kind, "flesh")) {
        t.footsteps = RtcwFootsteps::kFlesh;
      } else if (same(kind, "mech")) {
        t.footsteps = RtcwFootsteps::kMech;
      } else if (same(kind, "energy")) {
        t.footsteps = RtcwFootsteps::kEnergy;
      } else {
        return fail(why, w,
                    "footsteps '" + std::string(kind) +
                        "' is no kind; next: write default, boot, flesh, mech or energy");
      }
    } else if (same(word, "headoffset")) {
      for (float& v : t.head_offset) {
        const std::string_view n = w.word();
        if (n.empty()) break;
        v = float(decimal(n));
      }
    } else if (same(word, "sex")) {
      const std::string_view s = w.word();
      if (s.empty()) break;
      t.gender = (s[0] == 'f' || s[0] == 'F')   ? RtcwGender::kFemale
                 : (s[0] == 'n' || s[0] == 'N') ? RtcwGender::kNeuter
                                                : RtcwGender::kMale;
    } else if (same(word, "version")) {
      const std::string_view n = w.word();
      if (n.empty()) break;
      t.version = whole(n);
    } else if (same(word, "skeletal")) {
      t.skeletal = true;
    } else if (t.version < 2 && word[0] >= '0' && word[0] <= '9') {
      return fail(why, w,
                  "a version " + std::to_string(t.version) +
                      " table (clips without names) is not read; next: write VERSION 2 and name "
                      "each clip at the head of its line");
    } else if (same(word, "startanims")) {
      break;
    } else {
      return fail(
          why, w,
          "'" + std::string(word) + "' is not a setting; next: put STARTANIMS before the clips");
    }
  }
  if (t.version < 2)
    return fail(why, w,
                "a version " + std::to_string(t.version) +
                    " table is not read; next: write VERSION 2 before STARTANIMS");

  const auto most = size_t(rtcw_most_clips(release));
  int32_t gap = -1;
  for (;;) {
    const std::string_view name = w.word();
    if (name.empty() || same(name, "endanims")) break;
    if (t.clips.size() >= most)
      return fail(why, w, "more than " + std::to_string(most) + " clips; next: cut the table");
    RtcwClip c;
    c.name = std::string(name.substr(0, kRtcwClipName));
    for (char& ch : c.name)
      if (ch >= 'A' && ch <= 'Z') ch = char(ch + 32);
    const auto value = [&](const char* what, std::string_view& got) {
      got = w.word(true);
      if (!got.empty()) return true;
      return fail(why, w,
                  "clip '" + c.name + "' ends before its " + what +
                      "; next: give it first frame, frames, " +
                      "loop frames, rate and move speed on one line");
    };
    std::string_view n;
    if (!value("first frame", n)) return false;
    c.first = whole(n);
    const size_t index = t.clips.size();
    if (!t.skeletal) {
      if (index == kLegsFirst) gap = c.first - t.clips[kTorsoFirst].first;
      if (index >= kLegsFirst) c.first -= gap;
    }
    if (!value("frame count", n)) return false;
    c.frames = whole(n);
    if (!value("loop frames", n)) return false;
    c.loop_frames = whole(n);
    if (!value("rate", n)) return false;
    auto fps = int32_t(decimal(n));
    if (fps == 0) fps = 1;
    c.frame_ms = 1000 / fps;
    c.initial_ms = c.frame_ms;
    if (!value("move speed", n)) return false;
    c.move_speed = whole(n);
    n = w.word(true);
    if (n.empty()) {
      w.back();
    } else {
      c.blend_ms = whole(n);
    }
    if (release == RtcwRelease::kSingle) {
      n = w.word(true);
      if (n.empty()) {
        w.back();
        c.priority = c.name.starts_with("death") ? 99 : 0;
      } else {
        c.priority = whole(n);
      }
    }
    c.duration_ms = c.initial_ms + c.frame_ms * c.frames + c.blend_ms;
    if (c.name.starts_with("climb")) c.flags |= kRtcwClipLadder;
    if (c.name.find("firing") != std::string::npos) {
      c.flags |= kRtcwClipFiring;
      c.initial_ms = 40;
    }
    t.clips.push_back(std::move(c));
  }

  const std::string_view after = w.word();
  if (!after.empty() && same(after, "headframes")) {
    int32_t first_head = 0;
    const int32_t past = t.clips.size() > kLastFixedClip
                             ? t.clips[kLastFixedClip].first + t.clips[kLastFixedClip].frames
                             : 0;
    int i = 0;
    for (; i < kRtcwHeadClips; ++i) {
      if (w.word().empty()) break;
      const std::string_view first = w.word(true);
      if (first.empty()) break;
      if (i == 0) first_head = whole(first);
      t.head_clips[size_t(i)].first = whole(first) - (past + first_head);
      const std::string_view frames = w.word(true);
      if (frames.empty()) break;
      t.head_clips[size_t(i)].frames = whole(frames);
      w.word(true);  // a move speed, unused
    }
    if (i != kRtcwHeadClips)
      return fail(why, w,
                  "HEADFRAMES holds " + std::to_string(i) + " head clips, not " +
                      std::to_string(kRtcwHeadClips) + "; next: list all fifteen");
    t.head_clip_count = kRtcwHeadClips;
  }
  *out = std::move(t);
  return true;
}

}  // namespace ge::classic
