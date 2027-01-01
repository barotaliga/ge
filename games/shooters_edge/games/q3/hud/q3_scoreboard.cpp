// Quake III Arena's scoreboard: q3_scoreboard.hpp.
//
// ge:summary Quake III Arena's scoreboard laid out: heads, team bands, lines, the player's own
// ge:keywords q3 scoreboard q3_scoreboard_layout q3_place_words
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_scoreboard_test.cpp
#include "shooters_edge/games/q3/hud/q3_scoreboard.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

namespace shooters_edge::hud {

namespace {

constexpr float kCell = 16;               // a big letter
constexpr float kMarkX = 80;              // a line's marker
constexpr float kHeadX = 112;             // its head
constexpr float kLineX = 160;             // its words
constexpr float kHeadsY = 86;             // the column heads
constexpr float kListY = 118;             // the first line
constexpr float kListEnd = 420;           // the status bar's top: lines stop above it
constexpr float kTall = 40, kShort = 16;  // a line's height, few players and many

constexpr float kMinutesWide = 5 * kCell;  // the minutes and their gap

// The two forms a line takes.
struct Form {
  float step;       // from one line to the next
  float mark;       // a marker's side
  float mark_lift;  // how far above the words a marker starts
  float head, head_lift;
  float band_above;  // a team's band starts this far above its first line
  int most;          // lines the list holds
};
constexpr Form kFew{kTall, 32, 8, 48, 16, 16, static_cast<int>((kListEnd - kListY) / kTall)};
constexpr Form kMany{kShort, 16, 0, 16, 0, 8, static_cast<int>((kListEnd - kListY) / kShort) - 1};

// The column heads, left to right.
struct Head {
  const char* picture;
  float x;
};
constexpr Head kHeads[] = {{"menu/tab/score", 176},
                           {"menu/tab/ping", 264},
                           {"menu/tab/time", 344},
                           {"menu/tab/name", 416}};

constexpr const char* kSkill[] = {"menu/art/skill1", "menu/art/skill2", "menu/art/skill3",
                                  "menu/art/skill4", "menu/art/skill5"};

struct Sheet {
  const Q3BoardInput& in;
  std::vector<Q3HudOp>& ops;
  const Form& form;
  float fade;
  bool own_shown = false;

  Q3HudOp& add(Q3HudOp::Kind kind, float x, float y, float w, float h, Q3Tint tint) {
    Q3HudOp& op = ops.emplace_back();
    op.kind = kind;
    op.x = x, op.y = y, op.w = w, op.h = h;
    op.tint = tint;
    return op;
  }
  // A big line has its shadow and its colour marks; a small one (`cell_w` 8) neither.
  Q3HudOp& say(std::string_view line, float x, float y, float cell_w = kCell) {
    Q3HudOp& op = add(Q3HudOp::Kind::text, x, y, cell_w, kCell, {1, 1, 1, fade});
    op.text = line;
    op.shadow = cell_w == kCell;
    op.one_colour = !op.shadow;
    return op;
  }
  void say_centred(const std::string& line, float y) {
    say(line, (kQ3FieldWidth - kCell * static_cast<float>(q3_hud_text_length(line))) / 2, y);
  }
  void figure(std::string_view model, std::string_view flat, float x, float y, float side,
              float yaw = 180) {
    if (!in.icons_3d || model.empty()) {
      if (in.icons && !flat.empty())
        add(Q3HudOp::Kind::picture, x, y, side, side, {1, 1, 1, 1}).name = flat;
      return;
    }
    Q3HudOp& op = add(Q3HudOp::Kind::figure, x, y, side, side, {1, 1, 1, 1});
    op.name = model;
    op.fallback = flat;
    op.yaw = yaw;
  }

  // What stands left of the head: a flag carried, else a bot's skill or a handicap, and a
  // tournament's wins and losses.
  void marker(const Q3BoardRow& r, float y) {
    if (r.flag >= 1 && r.flag <= 3) {
      const auto f = static_cast<size_t>(r.flag);
      figure(in.flag_model[f], in.flag_icon[f], kMarkX, y - form.mark_lift, form.mark,
             q3_flag_sway(in.time));
      return;
    }
    const bool tournament = in.game_type == 1;
    const bool person_held_back = r.bot_skill == 0 && r.handicap < 100;
    if (r.bot_skill >= 1 && r.bot_skill <= 5) {
      if (in.icons)
        add(Q3HudOp::Kind::picture, kMarkX, y - form.mark_lift, form.mark, form.mark, {1, 1, 1, 1})
            .name = kSkill[r.bot_skill - 1];
    } else if (r.handicap < 100) {
      say(std::to_string(r.handicap), kMarkX, tournament ? y - kCell / 2 : y, 8);
    }
    if (tournament)
      say(std::to_string(r.wins) + "/" + std::to_string(r.losses), kMarkX,
          person_held_back ? y + kCell / 2 : y, 8);
  }

  void line(const Q3BoardRow& r, float y) {
    marker(r, y);
    figure(r.head_model, r.head_icon, kHeadX, y - form.head_lift, form.head);
    if (r.muted)  // on his head's lower corner, clear of the marker at its left
      add(Q3HudOp::Kind::muted, kHeadX + form.head - kCell, y - form.head_lift + form.head - kCell,
          kCell, kCell, {1, 1, 1, fade});
    char numbers[64];
    if (r.ping == -1)
      std::snprintf(numbers, sizeof numbers, " connecting    ");
    else if (r.team == 3 && r.ping == -2)
      std::snprintf(numbers, sizeof numbers, " SPECT     ");
    else if (r.team == 3)
      std::snprintf(numbers, sizeof numbers, " SPECT %3i ", r.ping);
    else
      std::snprintf(numbers, sizeof numbers, "%5i %4i ", r.score, r.ping);
    if (r.ping != -1 && in.tells_minutes) {
      const size_t used = std::strlen(numbers);
      std::snprintf(numbers + used, sizeof numbers - used, "%4i ", r.minutes);
    }
    if (r.client == in.client) {
      own_shown = true;
      // Lit in the place's colour: first blue, second red, third yellow, the rest (and anyone
      // watching or on a team) grey.
      const bool placed = in.own_team != 3 && in.game_type < 3;
      const int place = placed ? in.rank : -1;
      Q3Tint lit{0.7F, 0.7F, 0.7F, fade * 0.7F};
      if (place == 0) lit.r = 0, lit.g = 0;
      if (place == 1) lit.g = 0, lit.b = 0;
      if (place == 2) lit.b = 0;
      add(Q3HudOp::Kind::fill, kLineX + kCell, y, kQ3FieldWidth - 128, kCell + 1, lit);
    }
    say(std::string(numbers) + r.name, kLineX, y);
    if (r.ready) say("READY", kMarkX, y).one_colour = true;
  }

  // The lines of one team from `y` down, `room` at most; how many.
  int team(int which, float y, int room) {
    int n = 0;
    for (const Q3BoardRow& r : in.rows) {
      if (n >= room) break;
      if (r.team != which) continue;
      line(r, y + form.step * static_cast<float>(n));
      ++n;
    }
    return n;
  }
  // A team's lines over a band of its colour (laid over them, a third solid); the next free y.
  float banded(int which, float y, int& room) {
    const int n = team(which, y, room);
    const float tall = form.step * static_cast<float>(n);
    Q3HudOp& band = add(Q3HudOp::Kind::picture, 0, y - form.band_above, kQ3FieldWidth, tall + 16,
                        which == 1 ? Q3Tint{1, 0, 0, 0.33F} : Q3Tint{0, 0, 1, 0.33F});
    band.name = "gfx/2d/colorbar";
    room -= n;
    return y + tall + kCell;
  }
};

}  // namespace

std::string q3_place_words(int rank, bool tied) {
  static constexpr const char* kEnds[] = {"th", "st", "nd", "rd"};
  std::string out = tied ? "Tied for " : "";
  if (rank >= 1 && rank <= 3) {
    static constexpr char kMark[] = {'4', '1', '3'};  // blue, red, yellow
    out += '^';
    out += kMark[rank - 1];
    out += std::to_string(rank) + kEnds[rank] + "^7";
    return out;
  }
  const int last = rank % 10;
  const bool teen = rank >= 11 && rank <= 13;
  return out + std::to_string(rank) + kEnds[!teen && last >= 1 && last <= 3 ? last : 0];
}

bool q3_scoreboard_layout(const Q3BoardInput& in, std::vector<Q3HudOp>& out) {
  if (in.warm_up && !in.key) return false;  // a death in the warm-up brings up no board
  float fade = 1;
  if (!in.key && !in.forced) {
    const int since = in.time - in.let_go;
    if (in.let_go == 0 || since >= kQ3BoardFadeMs) return false;
    fade = static_cast<float>(kQ3BoardFadeMs - since) / static_cast<float>(kQ3BoardFadeMs);
  }
  const bool teams = in.game_type >= 3;
  Sheet s{in, out, static_cast<int>(in.rows.size()) > kFew.most ? kMany : kFew, fade};

  if (!in.fragged_by.empty()) s.say_centred("Fragged by " + std::string(in.fragged_by), 40);
  if (teams) {
    const int most = std::max(in.red, in.blue), least = std::min(in.red, in.blue);
    s.say_centred(in.red == in.blue ? "Teams are tied at " + std::to_string(in.red)
                                    : std::string(in.red > in.blue ? "Red" : "Blue") + " leads " +
                                          std::to_string(most) + " to " + std::to_string(least),
                  60);
  } else if (in.own_team != 3) {
    s.say_centred(
        q3_place_words(in.rank + 1, in.tied) + " place with " + std::to_string(in.own_score), 60);
  }
  for (const Head& h : kHeads) {
    const bool minutes = &h == &kHeads[2], name = &h == &kHeads[3];
    if (minutes && !in.tells_minutes) continue;
    const float x = name && !in.tells_minutes ? h.x - kMinutesWide : h.x;
    s.add(Q3HudOp::Kind::picture, x, kHeadsY, 64, 32, {1, 1, 1, 1}).name = h.picture;
  }

  int room = in.whole ? std::max(1, static_cast<int>(in.rows.size())) : s.form.most;
  float y = kListY;
  if (teams) {
    y += s.form.step / 2;
    const int first = in.red >= in.blue ? 1 : 2;
    y = s.banded(first, y, room);
    y = s.banded(3 - first, y, room);
  } else {
    const int n = s.team(0, y, room);
    room -= n;
    y += s.form.step * static_cast<float>(n) + kCell;
  }
  y += s.form.step * static_cast<float>(s.team(3, y, room)) + kCell;

  if (!s.own_shown) {
    const auto own = std::find_if(in.rows.begin(), in.rows.end(),
                                  [&](const Q3BoardRow& r) { return r.client == in.client; });
    if (own != in.rows.end()) s.line(*own, y);
  }
  return true;
}

void q3_watcher_board_layout(const Q3BoardInput& in, std::string_view motd, int clock_ms,
                             std::vector<Q3HudOp>& out) {
  constexpr float kGiantW = 32, kGiantH = 48, kLeft = 8, kRight = 632, kFirst = 160, kStep = 64;
  Q3HudOp& black = out.emplace_back();
  black.kind = Q3HudOp::Kind::fill;
  black.w = kQ3FieldWidth, black.h = kQ3FieldHeight;
  black.tint = {0, 0, 0, 1};
  const auto say = [&out](std::string_view line, float x, float y) {
    Q3HudOp& op = out.emplace_back();
    op.kind = Q3HudOp::Kind::text;
    op.x = x, op.y = y, op.w = kGiantW, op.h = kGiantH;
    op.tint = {1, 1, 1, 1};
    op.text = line;
    op.shadow = op.one_colour = true;
  };
  const auto wide = [](std::string_view line) {
    return kGiantW * static_cast<float>(q3_hud_text_length(line));
  };
  const auto centred = [&](std::string_view line, float y) {
    say(line, (kQ3FieldWidth - wide(line)) / 2, y);
  };
  const auto row = [&](std::string_view name, int score, float y) {
    const std::string number = std::to_string(score);
    say(name, kLeft, y);
    say(number, kRight - wide(number), y);
  };
  centred(motd.empty() ? std::string_view("Scoreboard") : motd, 8);
  const int seconds = std::max(clock_ms, 0) / 1000;
  const int tens = seconds % 60 / 10, ones = seconds % 10;
  centred(std::to_string(seconds / 60) + ":" + std::to_string(tens) + std::to_string(ones), 64);
  float y = kFirst;
  if (in.game_type >= 3) {
    row("Red Team", in.red, y);
    row("Blue Team", in.blue, y + kStep);
    return;
  }
  std::vector<const Q3BoardRow*> players;  // in the match, by their slot's number
  for (const Q3BoardRow& r : in.rows)
    if (r.team == 0) players.push_back(&r);
  std::sort(players.begin(), players.end(),
            [](const Q3BoardRow* a, const Q3BoardRow* b) { return a->client < b->client; });
  for (const Q3BoardRow* r : players) {
    row(r->name, r->score, y);
    y += kStep;
  }
}

}  // namespace shooters_edge::hud
