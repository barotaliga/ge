// Quake III Arena's HUD as a list (q3_hud.hpp): a board the frame's parts write on, each part a
// short function of the snapshot, and the two corner stacks that hand a row's height on.
//
// ge:summary Quake III Arena's HUD layout: the bar, the corners' rows, the middle, text as letters
// ge:keywords q3 hud q3_hud_layout q3_hud_letters number-field weapon-bar crosshair centre-print
// ge:keywords powerups scores warm-up vote health-tint colour-marks
// ge:skill ui shooter
// ge:test tests/shooters_edge_q3_hud_test.cpp
#include "shooters_edge/games/q3/hud/q3_hud.hpp"

#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>

#include "core/libm/libm.hpp"
#include "shooters_edge/games/q3/defs/q3_awards.hpp"

namespace shooters_edge::hud {

namespace gc = ge::classic;

namespace {

constexpr float kDigitW = 32, kDigitH = 48;  // a big number's digit
constexpr float kIcon = 48;
constexpr float kBig = 16;  // a letter of the HUD's own lines
constexpr float kBarY = kQ3FieldHeight - kDigitH;
constexpr float kRight = kQ3FieldWidth;
constexpr int kFadeMs = 200;  // what fades, fades over its last fifth of a second
constexpr int kVoteMs = 30000;
constexpr int kPowerBlinkMs = 5000;
constexpr int kPulseMs = 200;
constexpr int kJoltMs = 500;

constexpr Q3Tint kWhite{1, 1, 1, 1};
constexpr Q3Tint kAmber{1, 0.69F, 0, 1};
constexpr Q3Tint kRed{1, 0.2F, 0.2F, 1};
constexpr Q3Tint kGrey{0.5F, 0.5F, 0.5F, 1};

// The eight colours a mark in a line picks, by the mark's digit.
constexpr std::array<Q3Tint, 8> kMarkColours{{
    {0, 0, 0, 1},
    {1, 0, 0, 1},
    {0, 1, 0, 1},
    {1, 1, 0, 1},
    {0, 0, 1, 1},
    {0, 1, 1, 1},
    {1, 0, 1, 1},
    {1, 1, 1, 1},
}};

constexpr std::array<const char*, 11> kDigitPictures{
    "gfx/2d/numbers/zero_32b",  "gfx/2d/numbers/one_32b",   "gfx/2d/numbers/two_32b",
    "gfx/2d/numbers/three_32b", "gfx/2d/numbers/four_32b",  "gfx/2d/numbers/five_32b",
    "gfx/2d/numbers/six_32b",   "gfx/2d/numbers/seven_32b", "gfx/2d/numbers/eight_32b",
    "gfx/2d/numbers/nine_32b",  "gfx/2d/numbers/minus_32b",
};

// Where a mark starts at `i`: a caret with a letter after it that is no caret.
bool mark_at(std::string_view s, size_t i) {
  return s[i] == '^' && i + 1 < s.size() && s[i + 1] != '^';
}

Q3Tint with_alpha(Q3Tint t, float a) {
  t.a = a;
  return t;
}

// 1 while `since` is fresh, falling to 0 over the last fifth of a second of `shown` ms; 0 when
// it never happened or is over.
float fade(int now, int since, int shown) {
  if (since == 0) return 0;
  const int left = shown - (now - since);
  if (left <= 0) return 0;
  return left >= kFadeMs ? 1.0F : static_cast<float>(left) / static_cast<float>(kFadeMs);
}

std::string two_wide(int v) {
  char b[16];
  std::snprintf(b, sizeof b, "%2i", v);
  return b;
}

// The list being written, with the few shapes every part uses.
struct Board {
  const Q3HudInput& in;
  std::vector<Q3HudOp>& ops;
  Q3Anchor anchor = Q3Anchor::centre;  // the edge the ops added now are held to

  Q3HudOp& add(Q3HudOp::Kind kind, float x, float y, float w, float h, Q3Tint tint) {
    Q3HudOp& op = ops.emplace_back();
    op.kind = kind;
    op.anchor = anchor;
    op.x = x, op.y = y, op.w = w, op.h = h;
    op.tint = tint;
    return op;
  }
  void picture(std::string_view name, float x, float y, float w, float h, Q3Tint tint = kWhite) {
    if (name.empty()) return;
    add(Q3HudOp::Kind::picture, x, y, w, h, tint).name = name;
  }
  void fill(float x, float y, float w, float h, Q3Tint tint) {
    add(Q3HudOp::Kind::fill, x, y, w, h, tint);
  }
  Q3HudOp& say(std::string_view line, float x, float y, float cell_w, float cell_h,
               Q3Tint tint = kWhite, bool shadow = true) {
    Q3HudOp& op = add(Q3HudOp::Kind::text, x, y, cell_w, cell_h, tint);
    op.text = line;
    op.shadow = shadow;
    return op;
  }
  // A line with its middle on the field's middle.
  Q3HudOp& say_centred(std::string_view line, float y, float cell_w, float cell_h,
                       Q3Tint tint = kWhite) {
    const float wide = cell_w * static_cast<float>(q3_hud_text_length(line));
    return say(line, (kQ3FieldWidth - wide) / 2, y, cell_w, cell_h, tint);
  }
  // A line ending `inset` short of the right edge.
  void say_right(std::string_view line, float y, float inset, Q3Tint tint = kWhite) {
    say(line, kRight - inset - kBig * static_cast<float>(q3_hud_text_length(line)), y, kBig, kBig,
        tint);
  }
  // A model turned in a square, or its picture when the player wants flat icons, or nothing.
  void figure(std::string_view model, std::string_view flat, float x, float y, float size,
              float yaw, float pitch = 0, float away = 0, float lift = 0) {
    if (!in.on.icons_3d || model.empty()) {
      if (in.on.icons) picture(flat, x, y, size, size);
      return;
    }
    Q3HudOp& op = add(Q3HudOp::Kind::figure, x, y, size, size, kWhite);
    op.name = model;
    op.fallback = flat;
    op.yaw = yaw, op.pitch = pitch, op.away = away, op.lift = lift;
  }
  // A number in `places` digit cells, pushed to their right end; what does not fit shows the
  // nearest value that does.
  void number(float x, float y, int places, int value, Q3Tint tint) {
    static constexpr std::array<int, 5> kMost{0, 9, 99, 999, 9999};
    static constexpr std::array<int, 5> kLeast{0, 0, -9, -99, -999};
    places = std::clamp(places, 1, 4);
    value =
        std::clamp(value, kLeast[static_cast<size_t>(places)], kMost[static_cast<size_t>(places)]);
    char digits[8];
    const int n = std::snprintf(digits, sizeof digits, "%i", value);
    float at = x + 2 + kDigitW * static_cast<float>(places - n);
    for (int i = 0; i < n; ++i, at += kDigitW) {
      const size_t which = digits[i] == '-' ? 10U : static_cast<size_t>(digits[i] - '0');
      picture(kDigitPictures[which], at, y, kDigitW, kDigitH, tint);
    }
  }
  const Q3HudFace* face(int client) const {
    if (client < 0 || static_cast<size_t>(client) >= in.faces.size()) return nullptr;
    return &in.faces[static_cast<size_t>(client)];
  }
  bool alive() const { return in.health > 0; }
  bool team_game() const { return in.game_type >= 3; }
};

std::string_view slot(const std::array<std::string_view, kQ3HudSlots>& names, int i) {
  return i >= 0 && i < kQ3HudSlots ? names[static_cast<size_t>(i)] : std::string_view{};
}

// THE BAR: ammunition, health and armour left to right, each a number with its figure after it.
void bar(Board& b) {
  const Q3HudInput& in = b.in;
  if (in.team == 1) b.picture("gfx/2d/colorbar.tga", 0, 420, kQ3FieldWidth, 60, {1, 0, 0, 0.33F});
  if (in.team == 2) b.picture("gfx/2d/colorbar.tga", 0, 420, kQ3FieldWidth, 60, {0, 0, 1, 0.33F});

  const float after = 3 * kDigitW + 4;  // a three-digit number and the gap to its figure
  if (in.weapon > 0 && in.weapon < kQ3HudSlots) {
    const int rounds = in.ammo[static_cast<size_t>(in.weapon)];
    if (rounds > -1) b.number(0, kBarY, 3, rounds, in.firing ? kGrey : kAmber);
    const double sway = ge::core::libm::sin(static_cast<double>(in.time) / 1000.0);
    b.figure(slot(in.ammo_model, in.weapon), slot(in.weapon_icon, in.weapon), after, kBarY, kIcon,
             90 + 20 * static_cast<float>(sway), 0, 70);
  }

  const float health_x = 185;
  const bool odd_beat = ((in.time >> 8) & 1) != 0;
  const Q3Tint health = in.health > 100  ? kWhite
                        : in.health > 25 ? kAmber
                        : in.health > 0  ? (odd_beat ? kRed : kAmber)
                                         : kRed;
  b.number(health_x, kBarY, 3, in.health, health);

  // The player's own head, jolted away from a blow for half a second.
  float head = 60, head_x = health_x + after;
  if (in.hurt_since != 0 && in.time - in.hurt_since < kJoltMs) {
    const float gone = static_cast<float>(in.time - in.hurt_since) / static_cast<float>(kJoltMs);
    const float grown = 60 * (1.5F - 0.5F * gone);
    head_x -= (grown - head) * 0.5F * (1 + in.hurt_side);
    head = grown;
  }
  if (const Q3HudFace* me = b.face(in.client))
    b.figure(me->head_model, me->head_icon, head_x, kQ3FieldHeight - head, head, in.head_yaw,
             in.head_pitch);
  if (in.flag > 0 && in.flag < 4)
    b.figure(in.flag_model[static_cast<size_t>(in.flag)],
             in.flag_icon[static_cast<size_t>(in.flag)], health_x + after + kIcon, kBarY, kIcon,
             q3_flag_sway(in.time));

  if (in.armour > 0) {
    const float armour_x = 370;
    b.number(armour_x, kBarY, 3, in.armour, kAmber);
    b.figure("models/powerups/armor/armor_yel.md3", "icons/iconr_yellow", armour_x + after, kBarY,
             kIcon, static_cast<float>(in.time & 2047) * 360.0F / 2048.0F, 0, 90, -10);
  }
}

void crosshair(Board& b) {
  const Q3HudInput& in = b.in;
  if (in.on.crosshair <= 0 || in.watching) return;
  float size = in.on.crosshair_size;
  const int since = in.time - in.pickup_swell_since;
  if (in.pickup_swell_since != 0 && since > 0 && since < kPulseMs)
    size *= 1 + static_cast<float>(since) / static_cast<float>(kPulseMs);
  std::string name = "gfx/2d/crosshair";
  name.push_back(static_cast<char>('a' + in.on.crosshair % 10));
  Q3HudOp& op = b.add(Q3HudOp::Kind::picture,
                      kQ3FieldWidth / 2 + static_cast<float>(in.on.crosshair_x) - size / 2,
                      kQ3FieldHeight / 2 + static_cast<float>(in.on.crosshair_y) - size / 2, size,
                      size, in.on.crosshair_health ? q3_health_tint(in.health, in.armour) : kWhite);
  op.name = in.on.crosshair_styled ? std::string(kQ3StyledCrosshair) : name;
  op.square = true;  // round on a wide window too
}

// The name of the player under the crosshair, at half strength, fading out a second after the
// eye left them. Shown wherever the crosshair is.
void crosshair_name(Board& b) {
  const Q3HudInput& in = b.in;
  if (in.on.crosshair <= 0 || !in.on.crosshair_names) return;
  const Q3HudFace* who = b.face(in.aimed_at);
  const float seen = fade(in.time, in.aimed_since, kQ3AimedShownMs);
  if (who == nullptr || who->name.empty() || seen <= 0) return;
  b.say_centred(who->name, 170, kBig, kBig, with_alpha(kWhite, seen * 0.5F));
}

// The weapons owned in a row for a moment after a change, the chosen one framed and named.
void weapon_bar(Board& b) {
  const Q3HudInput& in = b.in;
  const float seen = fade(in.time, in.select_since, kQ3SelectShownMs);
  if (seen <= 0) return;
  const Q3Tint tint = with_alpha(kWhite, seen);
  int owned = 0;
  for (int w = 1; w < kQ3HudSlots; ++w) owned += (in.weapon_bits >> w) & 1;
  const float row_y = 380, pitch = 40, icon = 32;
  float x = kQ3FieldWidth / 2 - static_cast<float>(owned) * pitch / 2;
  for (int w = 1; w < kQ3HudSlots; ++w) {
    if (((in.weapon_bits >> w) & 1) == 0) continue;
    b.picture(slot(in.weapon_icon, w), x, row_y, icon, icon, tint);
    if (w == in.selected) b.picture("gfx/2d/select", x - 4, row_y - 4, pitch, pitch, tint);
    if (in.ammo[static_cast<size_t>(w)] == 0) b.picture("icons/noammo", x, row_y, icon, icon, tint);
    x += pitch;
  }
  if (const std::string_view name = slot(in.weapon_name, in.selected); !name.empty())
    b.say_centred(name, row_y - 22, kBig, kBig, tint).one_colour = true;
}

// A vote under way at the upper left, `title` naming whose: the seconds left, what, the counts.
void vote(Board& b, std::string_view title, int since, std::string_view what, int yes, int no,
          float y) {
  if (since == 0) return;
  const int left = std::max(0, (kVoteMs - (b.in.time - since)) / 1000);
  std::string line(title);
  line += "(" + std::to_string(left) + "):";
  line += what;
  line += " yes:" + std::to_string(yes) + " no:" + std::to_string(no);
  b.say(line, 0, y, 8, kBig, kWhite, false);
}

// Watching another player: "following" over their name in the largest letters, at the top.
bool following(Board& b) {
  const Q3HudInput& in = b.in;
  if (!in.following) return false;
  b.say_centred("following", 24, kBig, kBig);
  const Q3HudFace* who = b.face(in.client);
  b.say_centred(who != nullptr ? std::string_view(who->name) : std::string_view(), 40, 32, 48)
      .one_colour = true;
  return true;
}

// THE UPPER RIGHT, each row handing the next its top.
// The first `most` letters of `text`, its colour marks kept.
std::string first_letters(std::string_view text, int most) {
  std::string out;
  int letters = 0;
  for (size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '^' && i + 1 < text.size() && text[i + 1] != '^') {
      out += text.substr(i, 2);
      ++i;
    } else if (letters < most) {
      out += text[i];
      ++letters;
    }
  }
  return out;
}

// The team overlay when the player put it at `corner`: its rows from `y` down when `downwards`,
// else ending at `y`; the band against the right edge when `right`. Answers where the corner's
// next rows go: under it, or over it.
float team_overlay(Board& b, int corner, float y, bool right, bool downwards) {
  const Q3HudInput& in = b.in;
  if (in.on.team_overlay != corner || in.game_type < 3 || (in.team != 1 && in.team != 2)) return y;
  constexpr float kCell = 8;
  constexpr int kNameMost = 12, kPlaceMost = 16, kRowsMost = 8;
  std::vector<std::pair<const Q3HudMate*, const Q3HudFace*>> rows;
  int name_width = 0, place_width = 0;
  for (size_t i = 0; i < std::min<size_t>(in.mates.size(), kRowsMost); ++i) {
    const Q3HudFace* who = b.face(in.mates[i].client);
    if (who == nullptr || who->name.empty() || who->team != in.team) continue;
    rows.emplace_back(&in.mates[i], who);
    name_width = std::max(name_width, q3_hud_text_length(who->name));
  }
  if (rows.empty()) return y;
  name_width = std::min(name_width, kNameMost);
  for (size_t i = 1; i < in.places.size(); ++i)
    place_width = std::max(place_width, q3_hud_text_length(in.places[i]));
  place_width = std::min(place_width, kPlaceMost);
  const float w = static_cast<float>(name_width + place_width + 11) * kCell;
  const float h = static_cast<float>(rows.size()) * kCell;
  const float x = right ? kRight - w : 0;
  float row_y = downwards ? y : y - h;
  const float next = downwards ? y + h : y - h;
  b.picture("gfx/2d/colorbar.tga", x, row_y, w, h,
            in.team == 1 ? Q3Tint{1, 0, 0, 0.33F} : Q3Tint{0, 0, 1, 0.33F});
  const float names_w = static_cast<float>(name_width) * kCell;
  const float places_w = static_cast<float>(place_width) * kCell;
  for (const auto& [mate, who] : rows) {
    b.say(first_letters(who->name, kNameMost), x + kCell, row_y, kCell, kCell, kWhite, false);
    if (place_width > 0) {
      const size_t at = static_cast<size_t>(mate->place);
      std::string_view place = at < in.places.size() ? std::string_view(in.places[at]) : "";
      if (place.empty()) place = "unknown";
      b.say(first_letters(place, kPlaceMost), x + 2 * kCell + names_w, row_y, kCell, kCell, kWhite,
            false);
    }
    char standing[16];
    std::snprintf(standing, sizeof standing, "%3i %3i", mate->health, mate->armour);
    float at_x = x + 3 * kCell + names_w + places_w;
    b.say(standing, at_x, row_y, kCell, kCell, q3_health_tint(mate->health, mate->armour), false);
    at_x += 3 * kCell;  // the weapon's icon sits in the gap between the two numbers
    const std::string_view icon = slot(in.weapon_icon, mate->weapon);
    b.picture(icon.empty() ? std::string_view("gfx/2d/defer") : icon, at_x, row_y, kCell, kCell);
    // The powers from the band's outer end inwards.
    float power_x = right ? x : x + w - kCell;
    for (int p = 0; p < kQ3HudSlots; ++p) {
      const std::string_view power = slot(in.power_icon, p);
      if (((mate->powers >> p) & 1) == 0 || power.empty()) continue;
      b.picture(power, power_x, row_y, kCell, kCell);
      power_x += right ? -kCell : kCell;
    }
    row_y += kCell;
  }
  return next;
}

void upper_right(Board& b) {
  const Q3HudInput& in = b.in;
  float top = team_overlay(b, 1, 0, true, true);

  const auto row = [&](const std::string& line) {
    b.say_right(line, top + 2, 5);
    top += kBig + 4;
  };
  if (in.on.snapshot)
    row("time:" + std::to_string(in.snapshot_time) + " snap:" +
        std::to_string(in.snapshot_message) + " cmd:" + std::to_string(in.server_commands));
  if (in.on.fps > 0) row(std::to_string(in.on.fps) + "fps");
  if (in.on.timer) {
    const int seconds = (in.time - in.level_start) / 1000;
    char clock[24];
    std::snprintf(clock, sizeof clock, "%i:%02i", seconds / 60, seconds % 60);
    row(clock);
  }
  const Q3HudFace* by = b.face(in.attacker);
  if (in.on.attacker && by != nullptr && in.attacker != in.client && b.alive() &&
      in.attacker_since != 0 && in.time - in.attacker_since < kQ3AttackerShownMs) {
    const float head = 60;
    b.figure(by->head_model, by->head_icon, kRight - head, top, head, 180);
    b.say_right(by->name, top + head, 0, with_alpha(kWhite, 0.5F));
  }
}

// One score in its box, written leftwards from `x`; `mine` frames it in `colour`.
void score_box(Board& b, float& x, float y, int score, Q3Tint colour, bool framed) {
  const std::string line = two_wide(score);
  const float wide = kBig * static_cast<float>(line.size()) + 8;
  x -= wide;
  b.fill(x, y - 4, wide, kBig + 8, with_alpha(colour, 0.33F));
  if (framed) b.picture("gfx/2d/select", x, y - 4, wide, kBig + 8);
  b.say(line, x + 4, y, kBig, kBig);
}

// The scores' row; the top of what it took.
float scores(Board& b, float bottom) {
  const Q3HudInput& in = b.in;
  static constexpr Q3Tint kRedBox{1, 0, 0, 1}, kBlueBox{0, 0, 1, 1};
  static constexpr std::array<const char*, 3> kRedFlag{"icons/iconf_red1", "icons/iconf_red2",
                                                       "icons/iconf_red3"};
  static constexpr std::array<const char*, 3> kBlueFlag{"icons/iconf_blu1", "icons/iconf_blu2",
                                                        "icons/iconf_blu3"};
  const float y = bottom - (kBig + 8);
  float top = y, x = kRight;
  int limit = in.frag_limit;
  if (b.team_game()) {
    const bool flags = in.game_type == 4;
    const auto side = [&](int score, Q3Tint colour, int team, int state, const auto& pictures) {
      const float right = x;
      score_box(b, x, y, score, colour, in.team == team);
      if (!flags) return;
      top = y - (kBig + 8);
      if (state >= 0 && state <= 2)
        b.picture(pictures[static_cast<size_t>(state)], x, top - 4, right - x, kBig + 8);
    };
    side(in.runner_up, kBlueBox, 2, in.blue_flag, kBlueFlag);
    side(in.leader, kRedBox, 1, in.red_flag, kRedFlag);
    if (flags) limit = in.capture_limit;
  } else {
    // The player's own score takes the second box whenever it is not the leader's.
    const int second = in.leader != in.score ? in.score : in.runner_up;
    const bool playing = in.team != 3;
    if (second != kQ3NoScore) {
      const bool mine = playing && in.score == second && in.score != in.leader;
      score_box(b, x, y, second, mine ? kRedBox : kGrey, mine);
    }
    if (in.leader != kQ3NoScore) {
      const bool mine = playing && in.score == in.leader;
      score_box(b, x, y, in.leader, mine ? kBlueBox : kGrey, mine);
    }
  }
  if (limit != 0) {
    const std::string line = two_wide(limit);
    x -= kBig * static_cast<float>(line.size()) + 8;
    b.say(line, x + 4, y, kBig, kBig);
  }
  return top - 8;
}

// The powers running, the soonest to end lowest, each with its whole seconds left.
void powers(Board& b, float bottom) {
  const Q3HudInput& in = b.in;
  struct Running {
    int power, left;
  };
  std::array<Running, kQ3HudSlots> running{};
  size_t count = 0;
  for (int p = 0; p < kQ3HudSlots; ++p) {
    const int until = in.power_until[static_cast<size_t>(p)];
    if (until == 0 || slot(in.power_icon, p).empty()) continue;
    const int left = until - in.time;
    if (left < 0 || left > 999000) continue;  // over, or one that never ends
    running[count++] = {p, left};
  }
  std::stable_sort(running.begin(), running.begin() + static_cast<std::ptrdiff_t>(count),
                   [](const Running& a, const Running& c) { return a.left < c.left; });
  float y = bottom;
  for (size_t i = 0; i < count; ++i) {
    const Running& r = running[i];
    y -= kIcon;
    b.number(kRight - kIcon - 2 * kDigitW, y, 2, r.left / 1000, kRed);
    Q3Tint tint = kWhite;
    if (r.left < kPowerBlinkMs) {
      const float beat = static_cast<float>(r.left % 1000) / 1000.0F;
      tint = {beat, beat, beat, beat};
    }
    float size = kIcon;
    const int had = in.time - in.power_gained_since;
    if (in.power_gained == r.power && in.power_gained_since != 0 && had < kPulseMs)
      size *= 1 + 0.5F * (1 - static_cast<float>(had) / static_cast<float>(kPulseMs));
    b.picture(slot(in.power_icon, r.power), kRight - size, y + kIcon / 2 - size / 2, size, size,
              tint);
  }
}

void pickup(Board& b, float bottom) {
  const Q3HudInput& in = b.in;
  const float seen = fade(in.time, in.pickup_since, kQ3PickupShownMs);
  if (seen <= 0 || !b.alive()) return;
  const float y = bottom - kIcon;
  b.picture(in.pickup_icon, 8, y, kIcon, kIcon, with_alpha(kWhite, seen));
  b.say(in.pickup_name, kIcon + 16, y + (kIcon - kBig) / 2, kBig, kBig);
}

// The cell a headline's letters take: `wanted` wide unless the line would overrun the field.
float headline_cell(std::string_view line, float wanted) {
  const int letters = q3_hud_text_length(line);
  if (letters > 0 && static_cast<float>(letters) * wanted > kQ3FieldWidth)
    return static_cast<float>(static_cast<int>(kQ3FieldWidth / static_cast<float>(letters)));
  return wanted;
}

void headline(Board& b, std::string_view line, float y, float wanted, float tall) {
  const float cell = headline_cell(line, wanted);
  b.say_centred(line, y, cell, static_cast<float>(static_cast<int>(cell * tall)));
}

void warm_up(Board& b) {
  const Q3HudInput& in = b.in;
  if (in.warm_up == 0) return;
  if (in.warm_up < 0) {
    b.say_centred("Waiting for players", 24, kBig, kBig);
    return;
  }
  if (in.game_type == 1) {
    // The first two in the match, by client number.
    const Q3HudFace* duel[2] = {nullptr, nullptr};
    size_t found = 0;
    for (const Q3HudFace& f : in.faces)
      if (f.playing && found < 2) duel[found++] = &f;
    if (found == 2) headline(b, duel[0]->name + " vs " + duel[1]->name, 20, 32, 1.5F);
  } else {
    const char* kind = in.game_type == 0   ? "Free For All"
                       : in.game_type == 3 ? "Team Deathmatch"
                       : in.game_type == 4 ? "Capture the Flag"
                                           : "";
    headline(b, kind, 25, 32, 1.1F);
  }
  const int seconds = std::max(0, (in.warm_up - in.time) / 1000);
  const float cell = seconds == 0 ? 28.0F : seconds == 1 ? 24.0F : seconds == 2 ? 20.0F : 16.0F;
  headline(b, "Starts in: " + std::to_string(seconds + 1), 70, cell, 1.5F);
}

// The centred message: its lines one under another round `centre_y`, each cut at 50 letters.
void centre_message(Board& b) {
  const Q3HudInput& in = b.in;
  const float seen =
      fade(in.time, in.centre_since, static_cast<int>(in.on.centre_seconds * 1000.0F));
  if (seen <= 0 || in.centre.empty()) return;
  const Q3Tint tint = with_alpha(kWhite, seen);
  const float cell = static_cast<float>(in.centre_cell);
  const float tall = static_cast<float>(static_cast<int>(cell * 1.5F));
  const auto lines = 1 + std::count(in.centre.begin(), in.centre.end(), '\n');
  float y = static_cast<float>(in.centre_y) - static_cast<float>(lines) * kBig / 2;
  std::string_view rest = in.centre;
  for (;;) {
    const size_t end = rest.find('\n');
    const std::string_view whole = rest.substr(0, end);
    b.say_centred(whole.substr(0, 50), y, cell, tall, tint);
    y += tall;
    if (end == std::string_view::npos) break;
    rest.remove_prefix(end + 1);
  }
}

void watching(Board& b) {
  b.say_centred("SPECTATOR", 440, kBig, kBig);
  if (b.in.game_type == 1)
    b.say_centred("waiting to play", 460, kBig, kBig);
  else if (b.team_game())
    b.say_centred("press ESC and use the JOIN menu to play", 460, kBig, kBig);
}

}  // namespace

int q3_hud_text_length(std::string_view text) {
  int letters = 0;
  for (size_t i = 0; i < text.size(); ++i) {
    if (mark_at(text, i))
      ++i;
    else
      ++letters;
  }
  return letters;
}

void q3_hud_letters(const Q3HudOp& text, std::vector<Q3Letter>& out) {
  const auto pass = [&](float dx, float dy, Q3Tint ink, bool marks) {
    float x = text.x + dx;
    for (size_t i = 0; i < text.text.size(); ++i) {
      if (mark_at(text.text, i)) {
        ++i;
        if (marks)
          ink = with_alpha(kMarkColours[static_cast<uint8_t>(text.text[i] - '0') & 7], ink.a);
        continue;
      }
      const auto letter = static_cast<uint8_t>(text.text[i]);
      if (letter != ' ') out.push_back({x, text.y + dy, text.w, text.h, letter, ink});
      x += text.w;
    }
  };
  if (text.shadow) pass(2, 2, {0, 0, 0, text.tint.a}, false);
  pass(0, 0, text.tint, !text.one_colour);
}

float q3_flag_sway(int time) {
  return 60 * static_cast<float>(ge::core::libm::sin(static_cast<double>(time) / 2000.0));
}

Q3Tint q3_health_tint(int health, int armour) {
  if (health <= 0) return {0, 0, 0, 1};
  // Armour counts for as much as it would soak beside this health.
  const int soaks = static_cast<int>(static_cast<float>(health) * 0.66F / 0.34F);
  const int sum = health + std::min(armour, soaks);
  const auto ramp = [sum](float from, float span) {
    return std::clamp((static_cast<float>(sum) - from) / span, 0.0F, 1.0F);
  };
  return {1, sum > 60 ? 1.0F : ramp(30, 30), sum >= 100 ? 1.0F : ramp(66, 33), 1};
}

// A reward's medals in a row with its middle on the field's; from ten on, one medal and the count
// (the shared layout, games/q3/defs/q3_awards.hpp).
void reward(Board& b) {
  const Q3HudInput& in = b.in;
  const float seen = fade(in.time, in.reward_since, kQ3RewardShownMs);
  if (!in.on.rewards || seen <= 0 || in.reward_icon.empty() || in.reward_count <= 0) return;
  const Q3Tint tint = with_alpha(kWhite, seen);
  const std::string count = std::to_string(in.reward_count);
  const gc::Q3MedalLayout l = gc::q3_medal_layout(in.reward_count, int(count.size()));
  for (int i = 0; i < l.medals; ++i)
    b.picture(in.reward_icon, l.x + l.step * float(i), l.top, l.size, l.size, tint);
  if (l.count_shown) b.say(count, l.count_x, l.count_y, l.letter_w, l.letter_h, tint);
}

// The team chat box: the newest lines still in their time, the newest lowest, over a band the
// field's width tinted faintly by the player's team (green off one).
void team_chat(Board& b) {
  const Q3HudInput& in = b.in;
  const int room = std::min(in.on.team_chat_lines, kQ3TeamChatMost);
  if (room <= 0 || in.game_type < 3) return;
  constexpr float kCell = 8, kFloor = 420;
  const size_t total = in.team_chat.size();
  size_t first = total - std::min(total, static_cast<size_t>(room));
  while (first < total && in.time - in.team_chat[first].since > in.on.team_chat_ms) ++first;
  if (first == total) return;
  const float h = static_cast<float>(total - first) * kCell;
  const Q3Tint band = in.team == 1   ? Q3Tint{1, 0, 0, 0.33F}
                      : in.team == 2 ? Q3Tint{0, 0, 1, 0.33F}
                                     : Q3Tint{0, 1, 0, 0.33F};
  b.picture("gfx/2d/colorbar.tga", 0, kFloor - h, kQ3FieldWidth, h, band);
  for (size_t i = first; i < total; ++i)
    b.say(in.team_chat[i].text, kCell, kFloor - static_cast<float>(total - i) * kCell, kCell, kCell,
          kWhite, false);
}

// The blow's blood: a splash on the view toward where it came from, as large as its kick, fading
// over half a second. It hangs eight units before the eye, so on the field of a 90 degree view an
// eye unit is 40 of the field's.
void blood(Board& b) {
  const Q3HudInput& in = b.in;
  constexpr int kBloodMs = 500;
  constexpr float kAway = 8, kFieldPerUnit = kQ3FieldWidth / 2 / kAway;
  const int since = in.time - in.hurt_since;
  if (in.hurt_since == 0 || in.hurt_kick <= 0 || since <= 0 || since >= kBloodMs) return;
  const float x = kQ3FieldWidth / 2 + in.hurt_side * kAway * kFieldPerUnit;
  const float y = kQ3FieldHeight / 2 - in.hurt_up * kAway * kFieldPerUnit;
  const float half = in.hurt_kick * 3 * kFieldPerUnit;
  const float shown = 200.0F / 255.0F * (1 - static_cast<float>(since) / kBloodMs);
  b.picture("viewBloodBlend", x - half, y - half, 2 * half, 2 * half, with_alpha(kWhite, shown));
}

void q3_hud_layout(const Q3HudInput& in, std::vector<Q3HudOp>& out) {
  out.clear();
  if (!in.on.draw_2d || in.intermission) return;
  Board b{in, out};
  const auto held = [&b](Q3Anchor a) { b.anchor = a; };
  blood(b);
  if (in.watching) {
    watching(b);
    crosshair(b);
    crosshair_name(b);
  } else if (b.alive() && !in.scores_up) {
    if (in.on.status) bar(b);
    if (in.on.ammo_warning && in.low_ammo != 0)
      b.say_centred(in.low_ammo == 2 ? "OUT OF AMMO" : "LOW AMMO WARNING", 64, kBig, kBig);
    crosshair(b);
    crosshair_name(b);
    weapon_bar(b);
    held(Q3Anchor::right);
    b.picture(in.holdable_icon, kRight - kIcon, (kQ3FieldHeight - kIcon) / 2, kIcon, kIcon);
    b.picture(in.tech_icon, kRight - kIcon, (kQ3FieldHeight + kIcon) / 2, kIcon, kIcon);
    held(Q3Anchor::centre);
    reward(b);
  }
  held(Q3Anchor::left);
  if (!in.watching) team_chat(b);
  vote(b, "VOTE", in.vote_since, in.vote_text, in.vote_yes, in.vote_no, 58);
  vote(b, "TEAMVOTE", in.team_vote_since, in.team_vote_text, in.team_vote_yes, in.team_vote_no, 90);
  held(Q3Anchor::right);
  upper_right(b);
  powers(b, scores(b, team_overlay(b, 2, kBarY, true, false)));
  held(Q3Anchor::left);
  pickup(b, team_overlay(b, 3, kBarY, false, false));
  held(Q3Anchor::centre);
  if (!following(b)) warm_up(b);
  if (!in.scores_up) centre_message(b);
}

}  // namespace shooters_edge::hud
