// Quake III Arena's screen after a single-player arena: q3_postgame.hpp.
//
// ge:summary Quake III Arena's screen after a single-player arena: the report, awards, the buttons
// ge:keywords q3 single-player postgame report awards medals g_spscores g_spawards ladder
// ge:skill ui
// ge:test tests/shooters_edge_q3_postgame_test.cpp
#include "shooters_edge/games/q3/menu/q3_postgame.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <utility>

#include "gen3/text.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::menu {
namespace {

namespace ui = ge::ui;

// Each medal's picture, sound (in the sound folder) and name, by Q3Medal.
struct MedalLook {
  std::string_view picture, sound, name;
};
constexpr MedalLook kMedalLooks[kQ3MedalKinds] = {
    {"menu/medals/medal_accuracy", "feedback/accuracy.wav", "Accuracy"},
    {"menu/medals/medal_impressive", "feedback/impressive_a.wav", "Impressive"},
    {"menu/medals/medal_excellent", "feedback/excellent_a.wav", "Excellent"},
    {"menu/medals/medal_gauntlet", "feedback/gauntlet.wav", "Gauntlet"},
    {"menu/medals/medal_frags", "feedback/frags.wav", "Frags"},
    {"menu/medals/medal_victory", "feedback/perfect.wav", "Perfect"},
};
// Where each medal of the row along the top stands, in the order they were earned: alternately
// left and right of the middle, each pair a step further out than the last.
constexpr float kMedalLeft = 144, kMedalRight = 448, kMedalStep = 56;
constexpr float medal_column(size_t n) {
  const size_t pair = n >> 1U;  // 0 the nearest pair
  const float out = kMedalStep * static_cast<float>(pair);
  return n % 2 == 0 ? kMedalLeft - out : kMedalRight + out;
}
constexpr float kMedalTop = 64, kMedalSide = 48;
constexpr int kAccuracyFloor = 50;  // percent of the shots that hit to earn the accuracy medal
constexpr int kFragsStep = 100;     // a frags medal for each hundred over every arena
constexpr double kStandFor = 5, kWinnerAt = 1, kAwardFor = 2, kAwardsAtLeast = 5;
constexpr double kStepKeysWait = 0.25, kBoardTurn = 1.5, kPulseRate = 1000.0 / 75.0;
constexpr float kButtonW = 128, kButtonH = 64, kButtonsTop = 416;
constexpr float kWordH = 27;  // a proportional letter's height
constexpr float kBigLetter = 16;
constexpr float kBoardRight = 640, kBoardLine = 25 * kQ3SmallW, kBoardTie = 31 * kQ3SmallW;
constexpr float kNameWidest = 256;  // a name on the stand no wider than this, letters cut off

constexpr ui::Color kWhite = ui::hex(0xffffff), kYellow = ui::hex(0xffff00);

int medal_index(Q3Medal m) { return static_cast<int>(m); }

std::string medal_key(Q3Medal m) { return "a" + std::to_string(medal_index(m)); }

// `tally`'s count of `m` raised by `by` (nothing for 0).
void count_medal(std::string& tally, Q3Medal m, int by) {
  if (by == 0) return;
  const std::string key = medal_key(m);
  const int had = ge::gen3::read_int(ge::gen3::info_get(tally, key));
  ge::gen3::info_set(tally, key, std::to_string(had + by));
}

// The buttons along the bottom, each its pictures' stem and its box.
struct Button {
  Q3PostgameButton which;
  std::string_view art;
  ui::Rect box;
};
constexpr Button kButtons[] = {
    {Q3PostgameButton::menu, "menu/art/menu", {0, kButtonsTop, kButtonW, kButtonH}},
    {Q3PostgameButton::replay,
     "menu/art/replay",
     {320 - kButtonW / 2, kButtonsTop, kButtonW, kButtonH}},
    {Q3PostgameButton::next, "menu/art/next", {640 - kButtonW, kButtonsTop, kButtonW, kButtonH}},
};

bool pressed_any(const ui::MenuInput& in) {
  return in.up || in.down || in.left || in.right || in.accept || in.back || in.click ||
         in.letter != 0;
}

// The button under the pointer (in window px) on the screen `frame` lays out; null: none.
const Button* button_under(const ui::MenuInput& in, const OwnLookFrame& frame) {
  const Q3Layout l = q3_screen(frame);
  if (l.scale <= 0) return nullptr;
  const float x = (in.pointer_x - l.x) / l.scale, y = (in.pointer_y - l.y) / l.scale;
  for (const Button& b : kButtons)
    if (x >= b.box.x && x < b.box.x + b.box.w && y >= b.box.y && y < b.box.y + b.box.h) return &b;
  return nullptr;
}

void press(Q3PostgameScreen& s, Q3PostgameButton b) {
  switch (b) {
    case Q3PostgameButton::menu:
      s.lines.emplace_back("disconnect");
      s.lines.emplace_back("menu_singleplayer");
      break;
    case Q3PostgameButton::replay:
      if (!s.replay_line.empty()) s.lines.push_back(s.replay_line);
      break;
    case Q3PostgameButton::next:
      if (!s.next_line.empty()) s.lines.push_back(s.next_line);
      break;
  }
  s.closed = true;
}

void next_phase(Q3PostgameScreen& s, int phase) {
  s.phase = phase;
  s.phase_from = s.clock;
}

}  // namespace

int Q3Report::place() const {
  for (const Q3Placing& p : placings)
    if (p.client == you) return (p.rank & ~kQ3TiedRank) + 1;
  return static_cast<int>(kQ3MostPlacings);
}

bool q3_report_read(std::string_view words, Q3Report& out) {
  const std::vector<std::string_view> w = ge::gen3::split_words(words);
  constexpr size_t kFirstPlacing = 9;
  if (w.size() < kFirstPlacing || w[0] != "postgame") return false;
  const int32_t listed = std::max(ge::gen3::read_int(w[1]), 0);
  const size_t names_at = kFirstPlacing + 3 * size_t(listed) + 1;
  if (w.size() < names_at) return false;
  out = {};
  out.you = ge::gen3::read_int(w[2]);
  for (size_t k = 0; k < kQ3MedalKinds; k++) out.counts[k] = ge::gen3::read_int(w[3 + k]);
  out.map = std::string(w[names_at - 1]);
  for (size_t k = 0; k < size_t(listed) && k < kQ3MostPlacings; k++) {
    const size_t at = kFirstPlacing + 3 * k;
    Q3Placing p;
    p.client = ge::gen3::read_int(w[at]);
    p.rank = ge::gen3::read_int(w[at + 1]);
    p.score = ge::gen3::read_int(w[at + 2]);
    if (names_at + k < w.size()) p.name = std::string(w[names_at + k]);
    out.placings.push_back(std::move(p));
  }
  return true;
}

std::vector<Q3Award> q3_report_awards(const Q3Report& r, std::string& tally) {
  std::vector<Q3Award> out;
  const auto count = [&r](Q3Medal m) { return r.counts[size_t(medal_index(m))]; };
  if (const int hit = count(Q3Medal::accuracy); hit >= kAccuracyFloor) {
    count_medal(tally, Q3Medal::accuracy, 1);
    out.push_back({Q3Medal::accuracy, hit});
  }
  for (const Q3Medal m : {Q3Medal::impressive, Q3Medal::excellent, Q3Medal::gauntlet})
    if (const int n = count(m); n != 0) {
      count_medal(tally, m, n);
      out.push_back({m, n});
    }
  const auto hundreds = [&tally] {
    return ge::gen3::read_int(ge::gen3::info_get(tally, medal_key(Q3Medal::frags))) / kFragsStep;
  };
  const int before = hundreds();
  count_medal(tally, Q3Medal::frags, count(Q3Medal::frags));
  if (const int now = hundreds(); now > before) out.push_back({Q3Medal::frags, now * kFragsStep});
  if (count(Q3Medal::perfect) != 0) {
    count_medal(tally, Q3Medal::perfect, 1);
    out.push_back({Q3Medal::perfect, 1});
  }
  return out;
}

bool q3_keep_place(std::string& scores, int level, int place) {
  if (place < 1 || place > static_cast<int>(kQ3MostPlacings) || level < 0) return false;
  const std::string key = "l" + std::to_string(level);
  const int had = ge::gen3::read_int(ge::gen3::info_get(scores, key));
  if (had != 0 && had <= place) return false;
  return ge::gen3::info_set(scores, key, std::to_string(place));
}

int q3_best_place(std::span<const std::string> scores, int level) {
  int best = 0;
  const std::string key = "l" + std::to_string(level);
  for (const std::string& one : scores) {
    const int place = ge::gen3::read_int(ge::gen3::info_get(one, key));
    if (place >= 1 && place <= static_cast<int>(kQ3MostPlacings) && (best == 0 || place < best))
      best = place;
  }
  return best;
}

int q3_won_at(std::span<const std::string> scores, int level) {
  int skill = 0;
  for (size_t k = 0; k < scores.size(); ++k)
    if (ge::gen3::read_int(ge::gen3::info_get(scores[k], "l" + std::to_string(level))) == 1)
      skill = static_cast<int>(k) + 1;
  return skill;
}

int Q3Ladder::level_of(std::string_view map) const {
  for (size_t n = 0; n < levels.size(); n++)
    if (levels[n] != nullptr && ge::gen3::same_text(levels[n]->map, map))
      return static_cast<int>(n);
  return -1;
}

Q3Ladder q3_ladder(const std::vector<Q3Arena>& arenas) {
  Q3Ladder out;
  std::vector<const Q3Arena*> tiered, special;
  for (const Q3Arena& a : arenas) {
    if (!q3_arena_plays(a, 2)) continue;
    (a.special ? special : tiered).push_back(&a);
  }
  tiered.resize(tiered.size() / kQ3TierSize * kQ3TierSize);  // whole tiers only
  out.tiers = static_cast<int>(tiered.size()) / kQ3TierSize;
  out.levels = std::move(tiered);
  for (const Q3Arena* a : special) {
    const int n = static_cast<int>(out.levels.size());
    if (a->kind == "training" && out.training < 0) out.training = n;
    if (a->kind == "final" && out.final < 0) out.final = n;
    out.levels.push_back(a);
  }
  return out;
}

int q3_tier_won(const Q3Ladder& ladder, int level, std::span<const std::string> scores) {
  if (level < 0) return -1;
  const int tier = level / kQ3TierSize;
  if (tier >= ladder.tiers) {  // past the tiers: the training or the final
    if (level == ladder.training) return 0;
    return ladder.final < 0 || level == ladder.final ? ladder.tiers + 1 : -1;
  }
  for (int n = tier * kQ3TierSize; n < (tier + 1) * kQ3TierSize; n++)
    if (q3_best_place(scores, n) != 1) return -1;
  return tier + 1;
}

int q3_current_level(const Q3Ladder& ladder, std::span<const std::string> scores) {
  if (ladder.training >= 0 && q3_best_place(scores, ladder.training) != 1) return ladder.training;
  for (int n = 0; n < ladder.tiers * kQ3TierSize; n++)
    if (q3_best_place(scores, n) != 1) return n;
  return ladder.final;
}

int q3_tier_of(const Q3Ladder& ladder, int level) {
  if (level >= 0 && level == ladder.training) return -1;
  return std::min(level / kQ3TierSize, ladder.tiers);
}

int q3_selected_level(const Q3Ladder& ladder, std::string_view selection) {
  if (selection.empty()) return -1;
  const int n = ge::gen3::read_int(selection);
  const int set = n < 0 ? -1 : n / kQ3TierSize;
  if (set < 0) return ladder.training;
  if (set >= ladder.tiers) return set == ladder.tiers ? ladder.final : -1;
  return set * kQ3TierSize + n % kQ3TierSize;
}

bool q3_ladder_command(std::string_view word, Q3Record& record, int levels) {
  if (word == "newgame") {
    record = {};
    return true;
  }
  if (word == "iamacheater") {
    for (int n = 0; n < levels; n++)
      ge::gen3::info_set(record.scores[0], "l" + std::to_string(n), "1");
    for (int tier = 1; tier <= kQ3Films; tier++)  // every tier's film seen
      ge::gen3::info_set(record.videos, "tier" + std::to_string(tier), "1");
    return true;
  }
  if (word == "iamamonkey") {
    for (size_t m = 0; m < kQ3MedalKinds; m++)
      ge::gen3::info_set(record.awards, "a" + std::to_string(m), "100");
    return true;
  }
  return false;
}

int q3_next_level(const Q3Ladder& ladder, int level, int won, std::span<const std::string> scores) {
  int next = won == 0 ? 0 : level + 1;
  int furthest = q3_current_level(ladder, scores);
  if (furthest < 0) furthest = level;
  if (next / kQ3TierSize > furthest / kQ3TierSize || next / kQ3TierSize == ladder.tiers)
    next = furthest;
  return next >= 0 && size_t(next) < ladder.levels.size() && ladder.levels[size_t(next)] != nullptr
             ? next
             : -1;
}

std::vector<std::string> q3_tier_film(const Q3Ladder& ladder, int won, std::string& videos) {
  if (won < 0) return {};
  const std::string key = "tier" + std::to_string(won + 1);
  if (ge::gen3::read_int(ge::gen3::info_get(videos, key)) != 0) return {};
  ge::gen3::info_set(videos, key, "1");
  const int last = ladder.tiers + (ladder.final >= 0 ? 1 : 0);
  if (won == last) return {"disconnect", "cinematic end.roq"};
  return {"disconnect", "set ui_spSelection " + std::to_string(won * kQ3TierSize), "levelselect",
          "cinematic " + key + ".roq"};
}

std::string q3_arena_line(std::string_view map) {
  return "hostspmap " + std::string(map) + " g_gametype 2 g_dowarmup 0 g_spSkill $g_spSkill";
}

Q3PostgameScreen q3_postgame_open(Q3Report report, std::vector<Q3Award> awards) {
  Q3PostgameScreen s;
  s.report = std::move(report);
  s.awards = std::move(awards);
  s.focus = s.report.place() == 1 ? Q3PostgameButton::next : Q3PostgameButton::replay;
  // The win's tune or the loss's, round and round while the screen is up.
  s.music = s.report.place() == 1 ? "music music/win.wav" : "music music/loss.wav";
  return s;
}

bool q3_postgame_step(Q3PostgameScreen& s, const ui::MenuInput& in, double dt,
                      const OwnLookFrame& frame) {
  if (s.closed) return false;
  s.clock += dt;
  const bool keys = s.clock >= s.keys_from;
  if (keys && s.phase < 3 && pressed_any(in)) {  // a key goes on to what comes next
    if (s.phase == 1) s.lines.emplace_back("abort_podium");
    next_phase(s, s.phase + 1);
    s.keys_from = s.clock + kStepKeysWait;
    return true;
  }
  if (s.phase == 1) {
    if (!s.winner_said && s.clock - s.phase_from >= kWinnerAt) {
      s.winner_said = true;
      const bool won = s.report.place() == 1;
      if (won || !s.report.placings.empty())
        s.sounds.push_back(won ? std::string("player/announce/youwin.wav")
                               : "player/announce/" + s.report.placings[0].name + "_wins.wav");
    }
    if (s.clock - s.phase_from >= kStandFor) next_phase(s, 2);
  }
  if (s.phase == 2) {
    const double t = s.clock - s.phase_from;
    const double all = kAwardFor * static_cast<double>(s.awards.size());
    if (t >= all) {
      if (t >= kAwardsAtLeast) next_phase(s, 3);
    } else {
      const auto shown = static_cast<size_t>(t / kAwardFor);
      for (; s.awards_said <= shown && s.awards_said < s.awards.size(); s.awards_said++)
        s.sounds.emplace_back(kMedalLooks[medal_index(s.awards[s.awards_said].medal)].sound);
    }
  }
  if (s.phase == 3 && !s.film_lines.empty()) {  // a tier closed: its film, not the buttons
    for (std::string& line : std::exchange(s.film_lines, {})) s.lines.push_back(std::move(line));
    s.closed = true;
    return false;
  }
  if (s.phase != 3 || !keys) return true;
  const Button* under = in.pointer_moved || in.click ? button_under(in, frame) : nullptr;
  if (under != nullptr) s.focus = under->which;
  const int at = static_cast<int>(s.focus), n = static_cast<int>(std::size(kButtons));
  if (in.left) s.focus = static_cast<Q3PostgameButton>((at + n - 1) % n);
  if (in.right) s.focus = static_cast<Q3PostgameButton>((at + 1) % n);
  if (in.accept || (in.click && under != nullptr)) press(s, s.focus);
  return !s.closed;
}

const ui::Image* Q3PostgameArt::find(std::string_view path) const {
  const auto at = pictures.find(path);
  return at != pictures.end() ? &at->second : nullptr;
}

Q3PostgameArt q3_postgame_art(const FindFile& find, const PictureUpgrade& upgrade) {
  Q3PostgameArt art;
  art.look = load_q3_menu_art(find, upgrade);
  const auto keep = [&](std::string_view path) {
    if (std::optional<ui::Image> img = q3_picture(find, path))
      art.pictures.emplace(std::string(path), std::move(*img));
  };
  for (const MedalLook& m : kMedalLooks) keep(m.picture);
  for (const Button& b : kButtons)
    for (const std::string_view lit : {"_0", "_1"}) keep(std::string(b.art) + std::string(lit));
  return art;
}

namespace {

// `text` in the proportional letters, `x` its middle.
void words_centred(const Q3Pen& pen, const Q3Letters& letters, std::string_view text, float x,
                   float y, ui::Color c) {
  const float size = kWordH / letters.height;
  pen.words(letters, text, x - letters.width(text) * size / 2, y, size, c);
}

// `text` in the big letters (the small letters' sheet at 16 x 16), `x` its middle.
void big_centred(const Q3Pen& pen, const ui::Image& sheet, std::string_view text, float x, float y,
                 ui::Color c) {
  const float cell = static_cast<float>(sheet.width) / 16.0f;
  float left = x - kBigLetter * static_cast<float>(text.size()) / 2;
  for (const char ch : text) {
    const int code = static_cast<unsigned char>(ch);
    pen.cut(
        sheet,
        {static_cast<float>(code % 16) * cell, static_cast<float>(code >> 4) * cell, cell, cell},
        pen.at(left, y, kBigLetter, kBigLetter), c);
    left += kBigLetter;
  }
}

// A name cut until it fits on the stand.
std::string fitted(const Q3Letters& letters, std::string name) {
  while (!name.empty() && letters.width(name) * kWordH / letters.height > kNameWidest)
    name.pop_back();
  return name;
}

void draw_medals(const Q3Pen& pen, const Q3PostgameScreen& s, const Q3PostgameArt& art,
                 size_t count) {
  for (size_t n = 0; n < count && n < s.awards.size() && n < kQ3MedalKinds; n++) {
    const Q3Award& a = s.awards[n];
    const float x = medal_column(n);
    pen.picture(art.find(kMedalLooks[medal_index(a.medal)].picture),
                {x, kMedalTop, kMedalSide, kMedalSide});
    if (a.medal != Q3Medal::accuracy && a.amount == 1) continue;
    const std::string said = std::to_string(a.amount) + (a.medal == Q3Medal::accuracy ? "%" : "");
    big_centred(pen, art.look->small, said, x + kMedalSide / 2, kMedalTop + kMedalSide + 4,
                kYellow);
  }
}

// One placing's line of the board: "#1: name             12", the tie marked to its left.
void draw_placing(const Q3Pen& pen, const Q3PostgameScreen& s, const ui::Image& small, size_t n,
                  float y) {
  const size_t rows = s.report.placings.size();
  if (n > rows + 1) n -= rows + 2;
  if (n >= rows) return;
  const Q3Placing& p = s.report.placings[n];
  if ((p.rank & kQ3TiedRank) != 0) pen.small(small, "(tie)", kBoardRight - kBoardTie, y, kWhite);
  std::string name = p.name;
  if (name.size() < 16) name.resize(16, ' ');
  std::string score = std::to_string(p.score);
  if (score.size() < 2) score.insert(0, 2 - score.size(), ' ');
  const std::string line =
      "#" + std::to_string((p.rank & ~kQ3TiedRank) + 1) + ": " + name + " " + score;
  pen.small(small, line, kBoardRight - kBoardLine, y, kWhite);
}

}  // namespace

void q3_postgame_draw(const Q3PostgameScreen& s, const Q3PostgameArt& art, ui::DrawList& list,
                      const OwnLookFrame& frame) {
  if (!art.look) return;
  const Q3MenuArt& look = *art.look;
  const Q3Layout layout = q3_screen(frame);
  const Q3Pen pen{list, layout};
  // The stand's names: the winner a line above the two beside him.
  const std::vector<Q3Placing>& placed = s.report.placings;
  const float low = 480 - 64 - kWordH;
  if (placed.size() > 2)
    words_centred(pen, look.words, fitted(look.words, placed[2].name), 510, low, kWhite);
  if (placed.size() > 1)
    words_centred(pen, look.words, fitted(look.words, placed[1].name), 130, low, kWhite);
  if (!placed.empty())
    words_centred(pen, look.words, fitted(look.words, placed[0].name), 320, low - kWordH, kWhite);
  if (s.phase == 2) {
    const double t = s.clock - s.phase_from;
    const auto shown = static_cast<size_t>(t / kAwardFor);
    if (shown < s.awards.size()) {
      const auto fade = static_cast<float>(1.0 - std::fmod(t, kAwardFor) / kAwardFor);
      words_centred(pen, look.words, kMedalLooks[medal_index(s.awards[shown].medal)].name, 320,
                    kMedalTop, ui::Color{1, 1, 1, fade});
      draw_medals(pen, s, art, shown + 1);
    }
  }
  if (s.phase == 3) {
    draw_medals(pen, s, art, s.awards.size());
    const auto pulse = static_cast<float>(0.5 + 0.5 * std::sin(s.clock * kPulseRate));
    for (const Button& b : kButtons) {
      pen.picture(art.find(std::string(b.art) + "_0"), b.box);
      if (b.which == s.focus)
        pen.picture(art.find(std::string(b.art) + "_1"), b.box, ui::Color{1, 1, 1, pulse});
    }
  }
  if (!s.scoreboard) return;
  const size_t rows = placed.size();
  const size_t first = rows <= 3 ? 0 : static_cast<size_t>(s.clock / kBoardTurn) % (rows + 2);
  for (size_t k = 0; k < 3; k++)
    draw_placing(pen, s, look.small, first + k, kQ3SmallH * static_cast<float>(k));
}

namespace {

// The screen up in the menu: the report's screen, its pictures, and the window's size last drawn.
struct Up {
  Q3PostgameScreen screen;
  Q3PostgameArt art;
  ge::console::Console* console = nullptr;
  OwnLookFrame frame;
};

std::string setting(ge::console::Console& c, const std::string& name) {
  const ge::console::Cvar* v = c.cvars().find(name);
  return v != nullptr ? v->value : std::string();
}

// `menu_own newgame`, `iamacheater` or `iamamonkey`: the ladder's record changed and kept;
// `menu_own fight`: the arena `ui_spSelection` names started at `g_spSkill`; false for any other
// words.
bool ladder_word(const OwnScreenOpen& o) {
  ge::console::Console& c = *o.console;
  Q3Record record;
  for (int k = 1; k <= kQ3Skills; k++)
    record.scores[size_t(k - 1)] = setting(c, "g_spScores" + std::to_string(k));
  record.awards = setting(c, "g_spAwards");
  record.videos = setting(c, "g_spVideos");
  const std::vector<Q3Arena> arenas = o.files != nullptr
                                          ? read_q3_arenas(o.files->vfs, setting(c, "g_arenasFile"))
                                          : std::vector<Q3Arena>{};
  const Q3Ladder ladder = q3_ladder(arenas);
  if (o.words == "fight") {  // DIFFICULTY's FIGHT: the arena picked, at the skill picked
    const int level = q3_selected_level(ladder, setting(c, "ui_spSelection"));
    if (level < 0 || static_cast<size_t>(level) >= ladder.levels.size()) {
      c.print("No arena is picked on CHOOSE LEVEL.");
      return true;
    }
    const int skill = std::clamp(ge::gen3::read_int(setting(c, "g_spSkill")), 1, kQ3Skills);
    c.execute("hostspmap " + ladder.levels[static_cast<size_t>(level)]->map +
              " g_gametype 2 g_dowarmup 0 g_spSkill " + std::to_string(skill));
    return true;
  }
  const auto levels = static_cast<int>(ladder.levels.size());
  if (!q3_ladder_command(o.words, record, levels)) return false;
  const auto keep = [&c](const std::string& name, const std::string& value) {
    if (c.cvars().find(name) != nullptr) c.cvars().set(name, value, ge::console::Source::local);
  };
  for (int k = 1; k <= kQ3Skills; k++)
    keep("g_spScores" + std::to_string(k), record.scores[size_t(k - 1)]);
  keep("g_spAwards", record.awards);
  keep("g_spVideos", record.videos);
  if (o.words == "newgame") keep("ui_spSelection", "");
  if (o.words == "iamacheater") c.print("Every level is open at skill 1.");
  if (o.words == "iamamonkey") c.print("A hundred of every medal.");
  return true;
}

std::shared_ptr<void> open_up(const OwnScreenOpen& o) {
  Q3Report report;
  if (o.console == nullptr) return nullptr;
  if (ladder_word(o)) return nullptr;  // a command on the record: no screen
  if (!q3_report_read(o.words, report)) {
    o.console->print("That is not the report of a single-player arena.");
    return nullptr;
  }
  ge::console::Console& c = *o.console;
  // The place kept at the skill played, and the medals counted over every arena.
  std::vector<std::string> scores;
  for (int k = 1; k <= kQ3Skills; k++)
    scores.push_back(setting(c, "g_spScores" + std::to_string(k)));
  const std::vector<Q3Arena> arenas = o.files != nullptr
                                          ? read_q3_arenas(o.files->vfs, setting(c, "g_arenasFile"))
                                          : std::vector<Q3Arena>{};
  const Q3Ladder ladder = q3_ladder(arenas);
  const int level = ladder.level_of(report.map);
  const int skill = ge::gen3::read_int(setting(c, "g_spSkill"));
  if (level >= 0 && skill >= 1 && skill <= kQ3Skills &&
      q3_keep_place(scores[size_t(skill - 1)], level, report.place()))
    c.cvars().set("g_spScores" + std::to_string(skill), scores[size_t(skill - 1)],
                  ge::console::Source::local);
  std::string tally = setting(c, "g_spAwards");
  std::vector<Q3Award> awards = q3_report_awards(report, tally);
  c.cvars().set("g_spAwards", tally, ge::console::Source::local);
  const int won = report.place() == 1 ? q3_tier_won(ladder, level, scores) : -1;

  auto up = std::make_shared<Up>();
  up->console = o.console;
  up->screen = q3_postgame_open(std::move(report), std::move(awards));
  up->screen.scoreboard = setting(c, "ui_spScoreboard") != "0";
  up->screen.replay_line = "hostline map_restart 0";
  std::string videos = setting(c, "g_spVideos");
  up->screen.film_lines = q3_tier_film(ladder, won, videos);
  if (!up->screen.film_lines.empty() && c.cvars().find("g_spVideos") != nullptr)
    c.cvars().set("g_spVideos", videos, ge::console::Source::local);
  if (level >= 0)
    if (const int next = q3_next_level(ladder, level, won, scores); next >= 0)
      up->screen.next_line = q3_arena_line(ladder.levels[size_t(next)]->map);
  const ge::classic::content::SearchPath* files = o.files;
  up->art = q3_postgame_art(
      [files](std::string_view path, std::vector<uint8_t>& store) {
        store.clear();
        if (files != nullptr)
          if (const ge::vfs::FileRef* f = ge::vfs::find(files->vfs, path))
            if (!ge::vfs::read(files->vfs, *f, &store, nullptr)) store.clear();
        return std::span<const uint8_t>(store);
      },
      o.upgrade);
  return up;
}

bool update_up(void* screen, const ui::MenuInput& in, double dt) {
  Up& up = *static_cast<Up*>(screen);
  if (!up.screen.music.empty()) up.console->insert(std::exchange(up.screen.music, {}) + "\n");
  const bool open = q3_postgame_step(up.screen, in, dt, up.frame);
  for (const std::string& line : std::exchange(up.screen.lines, {}))
    up.console->insert(line + "\n");
  return open;
}

void draw_up(void* screen, ui::DrawList& list, int width, int height, double t) {
  Up& up = *static_cast<Up*>(screen);
  up.frame = {.width = width, .height = height, .t = t, .in_level = true};
  q3_postgame_draw(up.screen, up.art, list, up.frame);
}

void take_up_sounds(void* screen, std::vector<std::string>& names) {
  Up& up = *static_cast<Up*>(screen);
  for (std::string& name : std::exchange(up.screen.sounds, {})) names.push_back(std::move(name));
}

}  // namespace

const OwnScreen& q3_postgame_screen() {
  static const OwnScreen hooks{
      .open = &open_up, .update = &update_up, .draw = &draw_up, .take_sounds = &take_up_sounds};
  return hooks;
}

}  // namespace shooters_edge::menu
