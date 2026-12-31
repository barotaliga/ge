// The replay v2 face's memory: the record layout's numbers, the extension bits a body hangs on,
// what the walk remembers of each entity and player, the models, the text templates and the face
// that holds them all (demo_v2.cpp's walk and blocks share it; nothing else reads it).
//
// ge:summary The replay v2 face's memory: layout numbers, shapes, entity and player memory, models,
// ge:summary text templates
// ge:keywords replay-v2 face models predict entity player text-template residual shape internal
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_v2_test.cpp
#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <unordered_map>

#include "core/libm/libm.hpp"
#include "replay/codec.hpp"
#include "replay/commands.hpp"
#include "replay/stream.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_caption.hpp"
#include "shooters_edge/client/demos/demo_commands.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "tv/growing_file.hpp"

namespace shooters_edge::client::detail::demo_v2 {

namespace gr = ge::replay;

inline constexpr int kSet = 2, kMultiple = 3, kAll = 6;
inline constexpr uint32_t kMostBody = 1u << 20;  // a record's body past this is damage, bytes
inline constexpr uint32_t kFamilyFte = 0x58455446, kFamilyFte2 = 0x32455446,
                          kFamilyMvd = 0x3144564D;
inline constexpr uint32_t kFteFloatCoords = 0x8000, kFteChunkedDownloads = 0x20000000;
inline constexpr uint32_t kMvdFloatCoords = 0x1, kMvdHighLagTeleport = 0x2;
inline constexpr uint32_t kMultiviewTrack = 1;
inline constexpr uint32_t kBytesTrack =
    ge::tv::kRawStreamTrack;  // tv/growing_file.hpp's; a module's: its ReplayFace
// A client recording's own commands (demo_commands.hpp): past every game module's own track.
inline constexpr uint32_t kCommandsTrack = 16;
inline constexpr size_t kBytesBlock = size_t{256} << 10;
inline constexpr int64_t kBlockMs = 1000;
inline constexpr const char* kGame = kReplayGame;
// The newest coder revision this build writes, the file's behaviour version (`Face::coder`).
inline constexpr int kCoder = 2;

// An entity delta's flags (q1_demo_client.cpp's), as they sit in the word and the bytes after it.
inline constexpr uint32_t kOrigin1 = 1u << 9, kOrigin2 = 1u << 10, kOrigin3 = 1u << 11,
                          kAngle2 = 1u << 12;
inline constexpr uint32_t kFrame = 1u << 13, kRemove = 1u << 14, kMoreBits = 1u << 15;
inline constexpr uint32_t kAngle1 = 1u << 0, kAngle3 = 1u << 1, kModel = 1u << 2,
                          kColormap = 1u << 3;
inline constexpr uint32_t kSkin = 1u << 4, kEffects = 1u << 5, kEvenMore = 1u << 7,
                          kTrans = 1u << 17;
inline constexpr uint32_t kModelDbl = 1u << 19, kPlus512 = 1u << 21, kPlus1024 = 1u << 22;
inline constexpr uint32_t kYetMore = 1u << 23, kColourMod = 1u << 26;

// The extension bits a body's layout hangs on, set by the server data.
struct Shape {
  uint32_t fte = 0, mvd = 0;
  bool float_coords() const { return (fte & kFteFloatCoords) != 0; }
  bool float_origins() const { return (mvd & kMvdFloatCoords) != 0 || float_coords(); }
};

inline uint8_t size_ctx(int32_t residual) {
  const int n = gr::int_length(residual);
  return static_cast<uint8_t>(n > 15 ? 15 : n);
}

// `x` as a signed number of `n` bytes.
inline int32_t wrap(uint32_t x, int n) {
  if (n == 4) return static_cast<int32_t>(x);
  const int bits = 8 * n;
  x &= (1u << bits) - 1u;
  return x >= (1u << (bits - 1)) ? static_cast<int32_t>(x) - (1 << bits) : static_cast<int32_t>(x);
}
inline uint32_t mask_of(int n) { return n == 4 ? 0xFFFFFFFFu : (1u << (8 * n)) - 1u; }

// A float coordinate's eighths, the value its prediction runs on (0 for one out of range).
inline int32_t eighths(uint32_t bits) {
  const auto f = std::bit_cast<float>(bits);
  if (!(f < 1048576.0f && f > -1048576.0f)) return 0;
  return static_cast<int32_t>(f * 8.0f);
}
// Whether `bits` is exactly `k` eighths, so it can be written as `k`.
inline bool exact_eighths(uint32_t bits, int32_t& k) {
  k = eighths(bits);
  return std::bit_cast<uint32_t>(static_cast<float>(k) * 0.125f) == bits;
}

// The line through the last two values (written at `t` and `pt`) carried on to `now`, at most twice
// the last step's time ahead: a player is written when he changes, not every frame.
inline int64_t ahead(int64_t d, int64_t t, int64_t pt, int64_t now) {
  const int64_t step = t - pt, dt = now - t;
  if (step <= 0 || dt <= 0) return d;
  return d * std::min(dt, 2 * step) / step;
}

// How a frame number moved, the context its next is coded in: 0 not at all, 1 one on, 2 back, 3
// further on. An animation steps one on and wraps back, so the step before says the next.
inline uint8_t step_kind(uint32_t before, uint32_t now) {
  const int32_t step = wrap(now - before, 1);
  return step == 0 ? 0 : step == 1 ? 1 : step < 0 ? 2 : 3;
}

inline int32_t linear(int32_t o, int32_t po) {
  return static_cast<int32_t>(2u * static_cast<uint32_t>(o) - static_cast<uint32_t>(po));
}

// What the walk remembers to predict from; all of it starts over at a keyframe.
struct Ent {
  std::array<int32_t, 3> o{}, po{};
  std::array<uint32_t, 3> a{};
  uint32_t model = 0, frame = 0;
  uint8_t hi = 0, more = 0, skin = 0, effects = 0, colormap = 0;
  std::array<uint8_t, 3> oc{};
  std::array<int64_t, 3> ot{}, pot{};  // when each axis was written, ms (coder 2)
};
struct Pl {
  std::array<int32_t, 3> o{}, po{};
  std::array<int64_t, 3> ot{}, pot{}, at{}, pat{};  // when each was written, ms
  std::array<uint32_t, 3> a{}, pa{};
  uint32_t frame = 0, ping = 0, frags = 0, wframe = 0;
  uint8_t lo = 0, hi = 0, model = 0, skin = 0, effects = 0;
  std::array<uint8_t, 3> oc{}, ac{};
  uint8_t fc = 0;  // the last frame's step kind (step_kind)
};

template <size_t N>
using Ints = std::array<gr::IntModel, N>;

struct Models {
  // Bytes under a context: the record's head, the message ids, text, what has no model.
  gr::ByteModel ms, type, id, first_id, text, misc, raw, slot, stat_key;
  gr::ByteModel ent_hi, ent_more, ent_skin, ent_fx, ent_byte, pl_lo, pl_hi, pl_byte, sound, temp;
  gr::IntModel len, ent_n, ent_model, ent_frame, ent_angle, pl_wframe, stat, ping, frags;
  Ints<4> pl_frame;  // by the player's last frame step's kind (coder 2, `step_kind`)
  gr::IntModel number, set0, set1, tpl, tpl_count, seq;
  gr::IntModel copy_ref, copy_pre, copy_suf, copy_mid;  // a new template as a copy (coder 2)
  Ints<16> tnum;
  std::array<Ints<16>, 3> ent_o, pl_o, pl_a;  // by the axis's last residual's size
  Ints<3> point;
  gr::Prob more = gr::kProbHalf, tail = gr::kProbHalf, same_mask = gr::kProbHalf;
  gr::Prob float_raw = gr::kProbHalf;
  std::array<gr::Prob, 8> walked{};
  std::array<gr::Prob, 4> word_same{};
  std::array<gr::Prob, 256> end{}, end_first{}, type_hit{};
  Models() {
    walked.fill(gr::kProbHalf);
    word_same.fill(gr::kProbHalf);
    end.fill(gr::kProbHalf);
    end_first.fill(gr::kProbHalf);
    type_hit.fill(gr::kProbHalf);
  }
};

// TEXT is written as a template (its text with the whole numbers taken out) and its numbers: a
// template seen lately is its place in a list of the last 256, most recent first, and each number
// is the residual from the same template's last numbers (those of the last string that began with
// the same first number, when there was one: a player's slot, say). A team's info line repeated
// every few frames costs a few bits for what changed.
struct Template {
  std::string lits;  // count + 1 literals, each ended by a 0
  size_t count = 0;
  std::vector<int32_t> last;
  std::unordered_map<int32_t, std::vector<int32_t>> by_first;
};
inline constexpr size_t kTemplates = 256, kMostNumbers = 64;

struct Texts {
  std::vector<Template> mru;
  void to_front(size_t pos) {
    std::rotate(mru.begin(), mru.begin() + static_cast<std::ptrdiff_t>(pos),
                mru.begin() + static_cast<std::ptrdiff_t>(pos) + 1);
  }
  void add(Template t) {
    mru.insert(mru.begin(), std::move(t));
    if (mru.size() > kTemplates) mru.pop_back();
  }
  static int32_t predict(const Template& t, size_t j, int32_t first) {
    if (j > 0) {
      const auto it = t.by_first.find(first);
      if (it != t.by_first.end()) return it->second[j];
    }
    return t.last.empty() ? 0 : t.last[j];
  }
  // The numbers, and by the first of them with the time they came (ms since the keyframe).
  static void remember(Template& t, const std::vector<int32_t>& nums, int64_t clock) {
    t.last = nums;
    if (nums.empty()) return;
    std::vector<int32_t>& by = t.by_first[nums[0]];
    by = nums;
    by.push_back(static_cast<int32_t>(clock));
  }
};

// A new template's literals as a copy (coder 2): the recent template sharing the most letters with
// it at its start and its end, so only the middle is spelled. `ref` 0 when none shares enough.
inline constexpr size_t kCopyFrom = 64, kCopyLeast = 3;
struct Copy {
  size_t ref = 0, pre = 0, suf = 0;  // ref: the template's place in the list, 1-based
};
inline Copy best_copy(const Texts& tx, const std::string& lits) {
  Copy best;
  for (size_t r = 0; r < tx.mru.size() && r < kCopyFrom; r++) {
    const std::string& m = tx.mru[r].lits;
    const size_t most = std::min(lits.size(), m.size());
    size_t k = 0;
    while (k < most && lits[k] == m[k]) k++;
    size_t j = 0;
    while (j < most - k && lits[lits.size() - 1 - j] == m[m.size() - 1 - j]) j++;
    if (k + j > best.pre + best.suf) best = {r + 1, k, j};
  }
  if (best.pre + best.suf < kCopyLeast) best = {};
  return best;
}

inline bool is_digit(uint8_t c) { return c >= '0' && c <= '9'; }

// `str` as its literals (each ended by a 0) and its whole numbers: a run of up to 9 digits, a
// minus before it, written as the number prints (no leading zero, no "-0"), so the string is the
// literals and the numbers in turn.
inline void split(std::span<const uint8_t> str, std::string& lits, std::vector<int32_t>& nums) {
  lits.clear();
  nums.clear();
  std::string lit;
  const size_t n = str.size();
  for (size_t i = 0; i < n;) {
    const size_t j = i + (str[i] == '-' ? 1 : 0);
    if (j < n && is_digit(str[j])) {
      size_t k = j;
      while (k < n && is_digit(str[k])) k++;
      const size_t len = k - j;
      const bool canonical = len <= 9 && (len == 1 ? !(j > i && str[j] == '0') : str[j] != '0');
      if (canonical) {
        int32_t v = 0;
        for (size_t d = j; d < k; d++) v = v * 10 + (str[d] - '0');
        nums.push_back(j > i ? -v : v);
        lits += lit;
        lits += '\0';
        lit.clear();
      } else {
        lit.append(reinterpret_cast<const char*>(str.data() + i), k - i);
      }
      i = k;
      continue;
    }
    lit += static_cast<char>(str[i]);
    i++;
  }
  lits += lit;
  lits += '\0';
  if (nums.size() > kMostNumbers) {  // too many to model: the whole string as one literal
    lits.assign(reinterpret_cast<const char*>(str.data()), n);
    lits += '\0';
    nums.clear();
  }
}

// An entity list's word and the number it names, kept to guess the next list's words.
struct ListWord {
  uint32_t word = 0, n = 0;
};
inline constexpr uint32_t kMissed = 0x10000;  // what a guess returns when the word is not the guess

struct Face {
  // The coder's revision, the file's behaviour version: 2 spells a new text template as a copy of
  // a recent one's start and end and its own middle (`best_copy`), places a team-info line by its
  // player (`text_pred`) and adds contexts and timing to frames, sounds and entity origins (each
  // `f.coder >= 2`); 1 is read as it was written.
  int coder = kCoder;
  Shape shape;
  std::vector<ListWord> list;
  Texts texts;
  std::vector<Ent> ents = std::vector<Ent>(2048);
  std::array<Pl, 32> pl{};
  std::array<std::array<uint32_t, 256>, 32> stats{};
  std::array<int32_t, 3> point{};
  std::array<uint32_t, 2> set{};
  uint32_t mask = 0;
  uint8_t ms = 0, type = 0, slot = 0, stat_key = 0;
  int64_t clock = 0;                  // ms since the keyframe, the records' times summed
  uint32_t seq = 0;                   // the last delta list's sequence byte
  std::array<uint8_t, 256> follow{};  // the kind that last came after each kind
  std::unique_ptr<Models> m = std::make_unique<Models>();

  // Everything but the shape starts over (a keyframe).
  void restart() {
    std::fill(ents.begin(), ents.end(), Ent{});
    pl.fill(Pl{});
    for (auto& s : stats) s.fill(0);
    point = {};
    set = {};
    mask = 0;
    ms = type = slot = stat_key = 0;
    clock = 0;
    seq = 0;
    follow.fill(0);
    list.clear();
    texts = {};
    m = std::make_unique<Models>();
  }
};

// A text number's guess: the template's last numbers (`Texts::predict`), but a team-info line
// (coder 2) names a player by entity number and then where he stands, which his last origin says.
inline int32_t text_pred(const Face& f, const Template& t, size_t j, int32_t first) {
  static constexpr std::string_view kTeamInfo{"//tinfo \0", 9};
  if (f.coder >= 2 && j >= 1 && j <= 3 && t.count >= 4 && first >= 0 && first < 32 &&
      std::string_view(t.lits).substr(0, kTeamInfo.size()) == kTeamInfo) {
    const auto it = t.by_first.find(first);  // a copy for another viewer in the same frame
    if (it != t.by_first.end() && it->second.back() == static_cast<int32_t>(f.clock))
      return it->second[j];
    return f.pl[static_cast<size_t>(first)].o[j - 1] / 8;
  }
  return Texts::predict(t, j, first);
}
}  // namespace shooters_edge::client::detail::demo_v2
