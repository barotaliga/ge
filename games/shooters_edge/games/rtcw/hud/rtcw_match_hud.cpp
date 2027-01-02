// ge:summary The multiplayer HUD round its items: crosshair, chat, clock, goals, compass, side
// ge:keywords rtcw multiplayer rtcw_match_under rtcw_match_over compass goal-flags round-clock
// ge:keywords team-list chat notices vote complaint warmup spectator follow reinforcement
// ge:skill ui shooter
// ge:test tests/rtcw_match_hud_test.cpp
#include "shooters_edge/games/rtcw/hud/rtcw_match_hud.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>
#include <vector>

#include "core/libm/libm.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_classes.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud_parts.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_language.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_match_board.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_match_letters.hpp"

namespace shooters_edge::hud {

namespace gc = ge::classic;
using Side = RtcwHudOp::Side;

namespace {

constexpr size_t kKeptSide = 3, kKeptLives = 9;
constexpr float kMiddle = 320, kWide = 640;
constexpr int32_t kVoted = 0x20000;  // of the entity flags
constexpr RtcwTint kYellow{1, 1, 0, 1}, kRed{1, 0, 0, 1};
constexpr std::string_view kStrip = "gfx/2d/colorbar";
constexpr float kClockLeft = 5;

int32_t side_of(const RtcwHudInput& in) { return in.player->persistant[kKeptSide]; }
bool fights(int32_t side) { return side == kRtcwAxis || side == kRtcwAllies; }
bool moves_as(const RtcwHudInput& in, int32_t flag) { return (in.player->move_flags & flag) != 0; }
bool in_limbo(const RtcwHudInput& in) { return moves_as(in, gc::kRtcwFlagLimbo); }
bool follows(const RtcwHudInput& in) { return moves_as(in, gc::kRtcwFlagFollow); }
bool alive(const RtcwHudInput& in) { return in.player->stats[gc::kRtcwStatHealth] > 0; }

const RtcwMatchTexts& texts(const RtcwHudInput& in) { return *in.match->told->texts; }
const std::string& name_of(const RtcwHudInput& in, int32_t client) {
  static const std::string kNone;
  const auto& players = texts(in).players;
  return client >= 0 && size_t(client) < players.size() ? players[size_t(client)].name : kNone;
}
int32_t side_of(const RtcwHudInput& in, int32_t client) {
  const auto& players = texts(in).players;
  return client >= 0 && size_t(client) < players.size() ? players[size_t(client)].side : 0;
}
// The keys a word is on, as a line tells them; `unset` when it is on none.
std::string key_for(const RtcwHudInput& in, std::string_view word, std::string_view unset = "???") {
  std::string key = in.match->key ? in.match->key(word) : std::string();
  return key.empty() ? std::string(unset) : key;
}
std::string words(std::initializer_list<std::string_view> parts) {
  std::string out;
  for (const std::string_view p : parts) out += p;
  return out;
}
std::string class_letter(int32_t play_as) {
  constexpr std::string_view kLetters = "SMEL";
  return rtcw_say(kLetters.substr(size_t(std::clamp(play_as, 0, 3)), 1));
}

// ---- Under the items.

void draw_crosshair(const RtcwHudInput& in, RtcwHudOps& out) {
  constexpr float kField = 480, kOwnSize = 2;  // twice as large as the campaign's
  const gc::RtcwPlayerState& ps = *in.player;
  if (in.outside) return;
  if ((ps.entity_flags & gc::kRtcwFlagMountedGun) != 0) return rtcw_put_gun_sight(out);
  if (rtcw_put_scope(in, in.memory->chosen, out)) return;
  if (in.memory->binoculars) return rtcw_put_binoculars(out);
  if (ps.weapon == gc::kRtcwMpWeaponNone && side_of(in) != kRtcwWatchers) return;
  if (in.on.crosshair == 0 || ps.lean != 0 || in.paused) return;
  const RtcwTint tint = in.on.crosshair_health ? rtcw_crosshair_health(ps, in.on.crosshair_alpha)
                                               : RtcwTint{1, 1, 1, in.on.crosshair_alpha};
  if (rtcw_put_other_mark(in, tint, out)) return;
  std::string name = "gfx/2d/crosshair";
  name += char('a' + std::abs(in.on.crosshair) % 10);
  const float still = in.on.crosshair_size * kOwnSize;
  const auto mark = [&](std::string_view picture, float size) {
    put_picture(out,
                {in.on.crosshair_x + kMiddle - size / 2, in.on.crosshair_y + (kField - size) / 2,
                 size, size},
                picture, tint);
    out.back().square = true;
  };
  mark(name, still * (1 + float(ps.aim_spread) / 255 * 2));
  mark(name + "_alt", still);
}

void draw_fuse(const RtcwHudInput& in, RtcwHudOps& out) {
  const int32_t left = in.player->grenade_time_left;
  if (in.player->weapon != gc::kRtcwMpWeaponDynamite || left <= 0) return;
  const float pale = 1 - float(left % 1000) * 0.001F;
  const float solid = left < 300 ? float(left) / 300 : 1;
  put_centred(out, kMiddle, 170, kRtcwBigShaded, "Timer: 30", {1, pale, pale, solid * in.on.alpha});
}

// Who is, or a moment ago was, under the crosshair; his health while the server tells it.
void draw_looked_at(const RtcwHudInput& in, RtcwHudOps& out) {
  constexpr int32_t kShownMs = 1000;
  constexpr RtcwRect kBar{kMiddle - 55, 190, 110, 10};
  const int32_t who = in.match->looked_at, own = side_of(in);
  const float fresh = rtcw_hud_fresh(in.time, in.match->looked_since, kShownMs);
  if (who < 0 || fresh <= 0 || in.on.crosshair == 0 || !in.on.names) return;
  if (own != kRtcwWatchers && side_of(in, who) != own) return;
  std::string line = name_of(in, who);
  const RtcwMatchTold& told = *in.match->told;
  for (const RtcwMate& m : told.mates) {
    if (m.client != who) continue;
    line.insert(0, words({"[", class_letter(m.play_as), "] "}));
  }
  put_centred(out, kMiddle, 170, kRtcwSmall, plain(line), {1, 1, 1, fresh * 0.5F});
  if (told.looked_client != who) return;
  const float full = std::clamp(float(told.looked_health) / 100, 0.0F, 1.0F);
  put_fill(out, kBar, {1, 1, 1, 0.25F * fresh * in.on.alpha});
  put_fill(out, {kBar.x + 2, kBar.y + 2, (kBar.w - 4) * full, kBar.h - 4},
           {1, full, full, (0.25F + full * 0.5F * fresh) * in.on.alpha});
}

void draw_taken(const RtcwHudInput& in, RtcwHudOps& out) {
  constexpr int32_t kTakenMs = 3000;
  const RtcwHudMemory& m = *in.memory;
  if (m.taken.empty() || rtcw_hud_fresh(in.time, m.taken_since, kTakenMs) <= 0) return;
  put_text(out, 34, 388, {10, 10, 2}, rtcw_say(m.taken), kRtcwWhite);
}

// The side's chat, its last line at the foot, each over a strip of the side's colour.
void draw_chat(const RtcwHudInput& in, RtcwHudOps& out) {
  constexpr float kLeft = 8, kFoot = 385, kRow = 8, kStripSolid = 0.33F;
  const std::vector<RtcwSaidLine>& chat = in.match->told->chat;
  const int32_t side = side_of(in);
  RtcwTint strip{0, 1, 0, 1};
  if (fights(side)) strip = side == kRtcwAxis ? RtcwTint{1, 0, 0, 1} : RtcwTint{0, 0, 1, 1};
  const auto rows = std::min(size_t(std::max(in.on.chat_rows, 0)), kRtcwChatKept);
  if (rows == 0 || in.on.chat_ms <= 0) return;
  const size_t first = chat.size() > rows ? chat.size() - rows : 0;
  float y = kFoot - kRow * float(chat.size() - first);
  for (size_t n = first; n < chat.size(); ++n, y += kRow) {
    const float left = 1 - float(in.time - chat[n].at) / float(in.on.chat_ms);
    if (left <= 0) continue;
    const float solid = std::min(left, 1.0F);
    strip.a = kStripSolid * solid;
    put_picture(out, {0, y, kWide, kRow}, kStrip, strip);
    put_text(out, kLeft, y, kRtcwTiny, chat[n].text, {1, 1, 1, solid});
  }
}

// ---- Over the items.

void draw_question(const RtcwHudInput& in, RtcwHudOps& out) {
  constexpr float kLeft = 8, kFirst = 200, kSecond = 214;
  constexpr int32_t kVoteS = 30;
  const auto line = [&out](float y, std::string text) {
    put_text(out, kLeft, y, kRtcwTinyShaded, std::move(text), kYellow);
  };
  const std::string yes = key_for(in, "vote yes", "vote yes"),
                    no = key_for(in, "vote no", "vote no");
  const RtcwMatchTold& told = *in.match->told;
  if (told.complaint_until > in.time) {
    constexpr std::string_view kAnswered[] = {
        "Your complaint has been filed", "Complaint dismissed",
        "Server Host cannot be complained against", "You were team-killed by the Server Host"};
    if (const int32_t about = told.complaint_about; about < 0) {
      const auto answer = size_t(-(about + 1));
      if (answer < std::size(kAnswered)) line(kFirst, rtcw_say(kAnswered[answer]));
      return;
    }
    line(kFirst, rtcw_say("File complaint against %s for team-killing?",
                          {name_of(in, told.complaint_about)}));
    line(kSecond, rtcw_say("Press '%s' for YES, or '%s' for No", {yes, no}));
    return;
  }
  const RtcwVote& vote = texts(in).vote;
  if (vote.since == 0) return;
  const int32_t left = std::max(kVoteS - (in.time - vote.since) / 1000, 0);
  line(kFirst, rtcw_say("VOTE(%i):%s", {std::to_string(left), vote.on}));
  const std::string for_it = std::to_string(vote.yes), against = std::to_string(vote.no);
  if ((in.player->entity_flags & kVoted) != 0)
    line(kSecond, rtcw_say("Y:%i, N:%i", {for_it, against}));
  else
    line(kSecond, rtcw_say("YES(%s):%i, NO(%s):%i", {yes, for_it, no, against}));
}

std::string place_of(const RtcwHudInput& in, int32_t place) {
  const auto& places = texts(in).places;
  const bool known = place > 0 && size_t(place) < places.size() && !places[size_t(place)].empty();
  return rtcw_say(known ? std::string_view(places[size_t(place)]) : "unknown");
}

// The side's players in the upper right corner: class, name, place and health.
struct SideList {
  std::vector<const RtcwMate*> rows;
  int name_wide = 0, place_wide = 0;
  float x = kWide, w = 0;
};
constexpr float kListCell = 8;

SideList side_list(const RtcwHudInput& in) {
  constexpr int kMostName = 16, kMostPlace = 20, kBeside = 10, kAlone = 8;
  SideList list;
  const bool placed = in.on.side_list > 1;
  if (!fights(side_of(in)) || in.on.side_list == 0) return list;
  for (const RtcwMate& m : in.match->told->mates) {
    if (side_of(in, m.client) != side_of(in)) continue;
    list.rows.push_back(&m);
    list.name_wide = std::max(list.name_wide, shown_letters(name_of(in, m.client)));
    if (placed) list.place_wide = std::max(list.place_wide, shown_letters(place_of(in, m.place)));
  }
  if (list.rows.empty()) return list;
  list.name_wide = std::min(list.name_wide, kMostName);
  list.place_wide = std::min(list.place_wide, kMostPlace);
  list.w = float(list.name_wide + list.place_wide + (placed ? kBeside : kAlone)) * kListCell;
  list.x = kWide - list.w - 4;
  return list;
}

void draw_side(const RtcwHudInput& in, const SideList& list, RtcwHudOps& out) {
  if (list.rows.empty()) return;
  const float high = float(list.rows.size()) * kListCell;
  put_fill(out, {list.x, 0, list.w, high},
           side_of(in) == kRtcwAxis ? RtcwTint{0.5F, 0.25F, 0.25F, 0.25F * in.on.alpha}
                                    : RtcwTint{0.25F, 0.25F, 0.5F, 0.25F * in.on.alpha});
  put_outline(out, {list.x - 1, 0, list.w + 2, high + 2}, {0.4F, 0.4F, 0.4F, in.on.alpha});
  float y = 0;
  for (const RtcwMate* m : list.rows) {
    constexpr int32_t kWell = 80;
    RtcwTint tint = m->health > kWell ? kRtcwWhite : kYellow;
    if (m->health <= 0) tint = kRed;
    put_text(out, list.x + kListCell, y, kRtcwTiny, class_letter(m->play_as), kYellow);
    float x = list.x + 3 * kListCell;
    put_text(out, x, y, kRtcwTiny, plain(name_of(in, m->client), size_t(list.name_wide)), tint);
    x += float(list.name_wide + 2) * kListCell;
    if (list.place_wide > 0) {
      const std::string place = plain(place_of(in, m->place), size_t(list.place_wide));
      const int before = list.place_wide / 2 - int(place.size()) / 2;
      put_text(out, x + float(before) * kListCell, y, kRtcwTiny, place, tint);
    }
    x += float(list.place_wide + (list.place_wide > 0 ? 1 : -1)) * kListCell;
    std::string health = std::to_string(m->health);
    health.insert(0, 3 - std::min<size_t>(health.size(), 3), ' ');
    put_text(out, x, y, kRtcwTiny, std::move(health), tint);
    y += kListCell;
  }
}

// `text` as its lines: at a line's end, or at a blank once a line has 35 letters.
// A message's lines: from every 35th letter of the whole on, the next blank ends one.
std::vector<std::string> message_lines(std::string_view text) {
  constexpr size_t kLong = 35;
  std::vector<std::string> lines(1);
  size_t due = kLong;
  for (size_t n = 0; n < text.size(); ++n) {
    const bool folds = text[n] == ' ' && n >= due;
    if (folds) due = (n / kLong + 1) * kLong;
    if (folds || text[n] == '\n')
      lines.emplace_back();
    else
      lines.back() += text[n];
  }
  return lines;
}

constexpr RtcwLetter kMessage{8, 12, 2};

void draw_centre(const RtcwHudInput& in, RtcwHudOps& out) {
  constexpr int32_t kShownMs = 5000;
  constexpr float kFoot = 360, kHalfRow = 8;
  const RtcwHudMemory& m = *in.memory;
  const float fresh = rtcw_hud_fresh(in.time, m.centre_since, kShownMs);
  if (fresh <= 0) return;
  const std::vector<std::string> lines = message_lines(m.centre);
  float y = kFoot - float(lines.size()) * kHalfRow;
  for (const std::string& line : lines) {
    put_centred(out, kMiddle, y, kMessage, line, {1, 1, 1, fresh});
    y += kMessage.h;
  }
}

void draw_objective(const RtcwHudInput& in, RtcwHudOps& out) {
  constexpr float kFoot = 415, kHalfRow = 8;
  constexpr int32_t kShownMs = 250;
  const RtcwHudMemory& m = *in.memory;
  const float fresh = rtcw_hud_fresh(in.time, m.objective_since, kShownMs);
  if (fresh <= 0) return;
  const std::vector<std::string> lines = message_lines(m.objective);
  int most = 0;
  for (const std::string& line : lines) most = std::max(most, shown_letters(line));
  const float rows = float(lines.size()), top = kFoot - rows * kHalfRow;
  const float half = float(most) * kMessage.w / 2;
  // The box ends above the last line: a message ends in a line's end, so its last line is empty.
  const RtcwRect box{kMiddle - half - 5, top - 2, half * 2 + 14, (rows - 1) * kMessage.h + 6};
  put_picture(out, box, kStrip, {1, 1, 1, 0.5F * fresh});
  put_outline(out, box, {0, 0, 0, 0.5F * fresh * in.on.alpha});
  float y = top;
  for (const std::string& line : lines) {
    put_centred(out, kMiddle, y, kMessage, line, {1, 1, 1, fresh});
    y += kMessage.h;
  }
}

void draw_follow(const RtcwHudInput& in, RtcwHudOps& out) {
  if (!follows(in) && !in.on.named) return;
  constexpr float kLeft = 42;
  const std::string& name = name_of(in, in.player->client);
  if (!in_limbo(in) || !follows(in)) {
    put_text(out, kLeft, 68, kRtcwSmallShaded, rtcw_say("following"), kRtcwWhite);
    put_text(out, 120, 68, kRtcwBigShaded, name, kRtcwWhite);
    return;
  }
  const int32_t left = rtcw_match_wave_in(texts(in), side_of(in), in.time);
  put_text(out, kLeft, 68, kRtcwSmallShaded,
           in.player->persistant[kKeptLives] == 0
               ? rtcw_say("No more deployments this round")
               : rtcw_say("Deploying in %d seconds", {std::to_string(left)}),
           kRed);
  if (in.player->client == in.match->told->own) return;
  put_text(out, kLeft, 86, kRtcwSmallShaded, words({"(", rtcw_say("Following"), " ", name, ")"}),
           kRtcwWhite);
}

// What a stopwatch round asks of the player's side.
void draw_round(const RtcwHudInput& in, RtcwHudOps& out) {
  static constexpr RtcwLetter kLetter{10, 15, 2};
  const RtcwMatchTexts& t = texts(in);
  const int32_t side = side_of(in);
  const auto line = [&out](float y, std::string text) {
    put_centred(out, kMiddle, y, kLetter, std::move(text), kRtcwWhite);
  };
  line(140, words({rtcw_say("Stopwatch Round"), " ", std::to_string(t.round + 1)}));
  if (!fights(side)) return;
  line(160, rtcw_say(words({t.round == 0 ? "You are on the " : "You have been switched to the ",
                            side == kRtcwAxis ? "Axis" : "Allied", " team"})));
  if (t.round == 0) return;
  const bool holds = side == t.defender + 1;
  line(180, rtcw_say(!holds              ? "Try to beat the clock!"
                     : side == kRtcwAxis ? "Keep the Allies from beating the clock!"
                                         : "Keep the Axis from beating the clock!"));
}

void draw_warmup(const RtcwHudInput& in, RtcwHudOps& out) {
  constexpr RtcwLetter kLetter{12, 18, 2};
  const RtcwMatchTexts& t = texts(in);
  if (t.stage == RtcwMatchStage::fought || t.stage == RtcwMatchStage::shown) return;
  if (t.counts_to <= 0) {
    if (t.stage != RtcwMatchStage::waiting) return;
    put_centred(out, kMiddle, 120, kLetter, rtcw_say("Game Stopped - Waiting for more players"),
                kRtcwWhite);
    put_centred(out, kMiddle, 160, kLetter,
                rtcw_say("Waiting for %i players", {std::to_string(t.least_players)}), kRtcwWhite);
    put_centred(out, kMiddle, 180, kLetter, rtcw_say("or call a vote to start match"), kRtcwWhite);
    return;
  }
  const int32_t left = std::max((t.counts_to - in.time) / 1000, 0) + 1;
  put_centred(out, kMiddle, 120, kLetter,
              words({rtcw_say("(WARMUP) Match begins in:"), " ", std::to_string(left)}),
              kRtcwWhite);
  if (t.game == gc::kRtcwGameStopwatch) draw_round(in, out);
}

void draw_notices(const RtcwHudInput& in, const SideList& list, RtcwHudOps& out) {
  constexpr float kLeft = 8, kTop = 2, kRow = 8;
  // A line stops short of the side's list.
  const auto most = size_t(std::max(list.x / kRow - 1, 0.0F));
  float y = kTop;
  for (const RtcwSaidLine& said : in.match->told->notices) {
    const float left = 1 - float(in.time - said.at) / float(kRtcwNoticeMs);
    if (left <= 0) continue;
    std::string text = said.text;
    if (shown_letters(text) > int(most)) text = plain(text, most);
    put_text(out, kLeft, y, kRtcwTiny, std::move(text), {1, 1, 1, std::min(left * 2, 1.0F)});
    y += kRow;
  }
}

float turn_within(float degrees) { return degrees - 360 * std::round(degrees / 360); }

// Whether the server last told that client `n` of the player's side is down.
bool has_fallen(const RtcwHudInput& in, int32_t n) {
  const std::vector<RtcwMate>& mates = in.match->told->mates;
  return std::any_of(mates.begin(), mates.end(),
                     [n](const RtcwMate& m) { return m.client == n && m.health <= 0; });
}

// Where client `n` is: as the player is sent him, else where he was last `told`.
std::span<const float, 3> seen_at(const RtcwHudInput& in, int32_t n,
                                  std::span<const float, 3> told) {
  for (const gc::RtcwEntityState& e : in.match->entities)
    if (e.type == gc::kRtcwTypePlayer && e.number == n) return e.pos.base;
  return told;
}

// The needle turns with the player; what his side should know of stands on the ring's edge toward
// it, larger the nearer it is.
void draw_compass(const RtcwHudInput& in, RtcwHudOps& out) {
  constexpr RtcwRect kDial{290, 420, 60, 60};
  constexpr float kNorth = 90;
  constexpr int32_t kChargeMark = 14;  // the type of what is sent of a set charge
  const gc::RtcwPlayerState& ps = *in.player;
  const int32_t side = side_of(in);
  if (in_limbo(in) || side == kRtcwWatchers) return;
  const RtcwTint tint{1, 1, 1, in.on.alpha};
  const float yaw = ps.view_angles[1];
  put_picture(out, kDial, "gfx/2d/compass2", tint);
  out.back().turn = yaw - kNorth;
  put_picture(out, kDial, "gfx/2d/compass", tint);
  const auto mark = [&](std::span<const float, 3> at, std::string_view name) {
    constexpr float kFar = 2000, kLeast = 4, kGrows = 14, kRing = 25.456F;
    const float dx = ps.origin[0] - at[0], dy = ps.origin[1] - at[1], dz = ps.origin[2] - at[2];
    constexpr double kDegrees = 180 / std::numbers::pi;
    const auto toward = float(ge::core::libm::atan2(double(dy), double(dx)) * kDegrees);
    const double angle = double(turn_within(yaw - toward) + kNorth) / kDegrees;
    const float far = std::min(std::sqrt(dx * dx + dy * dy + dz * dz) / kFar, 1.0F);
    const float size = kLeast + kGrows * (1 - far);
    put_picture(
        out,
        {kDial.x + kDial.w / 2 + kRing * float(ge::core::libm::cos(angle)) - size / 2,
         kDial.y + kDial.h / 2 + kRing * float(ge::core::libm::sin(angle)) - size / 2, size, size},
        name, tint);
  };
  const int32_t play_as = ps.stats[gc::kRtcwStatPlayerClass];
  for (const gc::RtcwEntityState& e : in.match->entities) {
    if (e.type == kChargeMark && play_as == gc::kRtcwMpEngineer && e.team != side)
      mark(e.pos.base, "sprites/destroy");
    if (e.type != gc::kRtcwTypePlayer || e.number != e.client || e.client == ps.client) continue;
    if (side_of(in, e.client) != side) continue;
    const bool dead = (e.flags & gc::kRtcwFlagDead) != 0;
    if (dead && play_as == gc::kRtcwMpMedic) mark(e.pos.base, "sprites/medic_revive");
  }
  for (size_t n = 0; n < kRtcwMatchPlayers; ++n) {
    const auto who = int32_t(n);
    const RtcwSpoke& spoke = in.match->told->spoke[n];
    if (spoke.until <= in.time || who == ps.client || side_of(in, who) != side) continue;
    if (!has_fallen(in, who)) mark(seen_at(in, who, spoke.at), spoke.sign);
  }
}

// How two sides stand who score by holding: a bar down the edge, red over blue.
void draw_held(const RtcwHudInput& in, float foot, RtcwHudOps& out) {
  constexpr size_t kAxisHeld = 8, kAlliesHeld = 9;
  constexpr float kLeft = 32, kTop = 68, kBar = 5, kFaint = 0.15F;
  const auto red = float(in.player->stats[kAxisHeld]), blue = float(in.player->stats[kAlliesHeld]);
  const float share = red + blue > 0 ? red / (red + blue) : 0.5F;
  const float high = foot - kTop - 4;
  if (high <= 0) return;
  const float a = in.on.alpha;
  const auto solid = [a](float mine) { return mine > 0.5F ? a : a * (mine + kFaint); };
  put_fill(out, {kLeft, kTop, kBar, high * share}, {1, 0, 0, solid(share)});
  put_fill(out, {kLeft, kTop + high * share, kBar, high * (1 - share)},
           {0, 0, 1, solid(1 - share)});
}

// The time left: it breathes once the round has run out.
void draw_time(const RtcwHudInput& in, RtcwHudOps& out) {
  constexpr float kTop = 48;
  constexpr double kBreathsPerMs = 0.002;
  const int32_t left = rtcw_match_time_left(texts(in), in.time);
  const double breath = left < 0 ? ge::core::libm::sin(double(in.time) * kBreathsPerMs) : 1;
  put_text(out, kClockLeft, kTop, kRtcwSmall, rtcw_clock(std::max(left, 0)),
           faded(kRtcwWhite, in.on.alpha * std::abs(float(breath))));
}

// The column of the goals' flags: its frame, the place of a flag, how solid the back and a flag
// are.
struct ColumnLook {
  RtcwTint frame, no_flag;
  float back, flag;
};
constexpr RtcwTint of_bytes(uint32_t rgba) {
  const auto part = [rgba](uint32_t shift) { return float(rgba >> shift & 0xFFU) / 255.0F; };
  return {part(24), part(16), part(8), part(0)};
}
constexpr ColumnLook kColumn{.frame = of_bytes(0x4D4D4DB3),
                             .no_flag = of_bytes(0x40616180),
                             .back = 1.0F / 5,
                             .flag = 7.0F / 10};

// The goals' flags in a framed column, each by its holder; `top` its first row. Returns its foot.
float draw_goal_column(const RtcwHudInput& in, float top, RtcwHudOps& out) {
  constexpr float kFlagWide = 24, kFlagHigh = 14, kGap = 4;
  const std::vector<RtcwGoal>& goals = texts(in).goals;
  if (goals.empty()) return top;
  const float a = in.on.alpha, foot = top + (kFlagHigh + kGap) * float(goals.size());
  put_outline(out, {kClockLeft - 1, top - 1, kFlagWide + 2, foot - top - 2},
              faded(kColumn.frame, a * a));
  put_picture(out, {kClockLeft, top, kFlagWide, foot - top - kGap}, kStrip,
              faded(kRtcwWhite, kColumn.back * a));
  RtcwRect row{kClockLeft, top, kFlagWide, kFlagHigh};
  for (const RtcwGoal& goal : goals) {
    put_picture(out, row, kStrip, faded(kColumn.no_flag, a));
    if (goal.holder == 0 || goal.holder == 1)
      put_picture(out, row, kRtcwSideFlags[size_t(goal.holder)],
                  faded(kRtcwWhite, kColumn.flag * a));
    row.y += kFlagHigh + kGap;
  }
  return foot;
}

// Whether the player runs with what the other side wants back.
bool carries_goal(const RtcwHudInput& in) {
  constexpr uint32_t kCarried =
      1U << uint32_t(gc::kRtcwMpPowerRedflag) | 1U << uint32_t(gc::kRtcwMpPowerBlueflag);
  return std::ranges::any_of(in.match->told->mates, [&in](const RtcwMate& m) {
    return m.client == in.player->client && (uint32_t(m.powers) & kCarried) != 0;
  });
}

void draw_clock(const RtcwHudInput& in, RtcwHudOps& out) {
  constexpr float kUnderTime = 68, kWatch = 30, kUnderWatch = 34, kLoad = 48;
  const RtcwMatchTexts& t = texts(in);
  const RtcwTint plain = faded(kRtcwWhite, in.on.alpha);
  draw_time(in, out);
  float y = kUnderTime;
  if (t.game == gc::kRtcwGameStopwatch) {
    put_picture(out, {kClockLeft - 2, y, kWatch, kWatch},
                t.round == 0 ? "sprites/stopwatch1" : "sprites/stopwatch2", plain);
    y += kUnderWatch;
  }
  y = draw_goal_column(in, y, out);
  if (t.game == gc::kRtcwGameCaptureHold) draw_held(in, y, out);
  if (carries_goal(in))
    put_picture(out, {kClockLeft - 12, y + 4, kLoad, kLoad}, "models/multiplayer/treasure/treasure",
                plain);
  y += carries_goal(in) ? kLoad : 0;
  // Quake II's tech he carries (`cr_techs`), by its own game's picture.
  constexpr int32_t kTechs = 4;
  constexpr float kTech = 24;
  if (const int32_t tech = in.player->stats[gc::kRtcwStatTech]; tech > 0 && tech <= kTechs)
    put_picture(out, {kClockLeft, y + 4, kTech, kTech},
                "worn:pics/tech" + std::to_string(tech) + ".pcx", plain);
}

void draw_watcher_help(const RtcwHudInput& in, RtcwHudOps& out) {
  if (side_of(in) != kRtcwWatchers || in.match->side_menu) return;
  constexpr float kLeft = 80;
  put_text(out, kLeft, 408, kRtcwTiny,
           rtcw_say("- Press %s to open Limbo Menu", {key_for(in, "OpenLimboMenu", "ESCAPE")}),
           kRtcwWhite);
  put_text(out, kLeft, 416, kRtcwTiny,
           rtcw_say("- Press %s to open quick message menu", {key_for(in, "mp_QuickMessage")}),
           kRtcwWhite);
  put_text(out, kLeft, 424, kRtcwTiny,
           rtcw_say("- Press %s to follow next player", {key_for(in, "+attack")}), kRtcwWhite);
}

// Dead, and not yet in the queue for the next wave. Told to him alone: who watches him can press no
// jump for him, and reads whom he follows in the same place.
void draw_waiting(const RtcwHudInput& in, RtcwHudOps& out) {
  if (alive(in) || in_limbo(in) || follows(in) || in.on.named || !fights(side_of(in))) return;
  constexpr float kLeft = 42;
  const RtcwTint tint{1, 1, 1, in.on.alpha};
  put_text(out, kLeft, 68, kRtcwSmall, rtcw_say("You are wounded and waiting for a medic."), tint);
  put_text(out, kLeft, 86, kRtcwSmall, rtcw_say("Press JUMP to go into reinforcement queue."),
           tint);
  const int32_t left = rtcw_match_wave_in(texts(in), side_of(in), in.time);
  put_text(out, kLeft, 104, kRtcwSmall,
           in.player->persistant[kKeptLives] == 0
               ? rtcw_say("No more reinforcements this round.")
               : rtcw_say("Reinforcements deploy in %d seconds.", {std::to_string(left)}),
           tint);
}

bool drawn(const RtcwHudInput& in) {
  return in.player != nullptr && in.memory != nullptr && in.match->told != nullptr &&
         in.match->told->texts != nullptr && in.on.draw_2d && !in.camera;
}
bool match_over(const RtcwHudInput& in) {
  return in.player->move_type == gc::kRtcwMoveIntermission;
}

// What `draw` puts on the list stands at that edge of a screen wider than the field.
template <class F>
void against(RtcwHudOp::Side side, RtcwHudOps& out, F&& draw) {
  const size_t first = out.size();
  draw();
  for (size_t i = first; i < out.size(); ++i) out[i].side = side;
}

}  // namespace

std::string rtcw_clock(int32_t ms) {
  const int32_t s = ms / 1000;
  std::string out = std::to_string(s / 60);
  out += ':';
  out += char('0' + s % 60 / 10);
  out += char('0' + s % 10);
  return out;
}

int32_t rtcw_match_time_left(const RtcwMatchTexts& t, int32_t time) {
  constexpr float kMinuteMs = 60000;
  return int32_t(t.limit_minutes * kMinuteMs) - (time - t.begun);
}

int32_t rtcw_match_wave_in(const RtcwMatchTexts& t, int32_t side, int32_t time) {
  const int32_t wave = t.wave_ms[side == kRtcwAxis ? 0 : 1];
  return wave > 0 ? 1 + (wave - time % wave) / 1000 : 1;
}

bool rtcw_match_items_up(const RtcwHudInput& in) {
  return drawn(in) && in.on.status && !match_over(in) && side_of(in) != kRtcwWatchers &&
         (alive(in) || follows(in));
}

void rtcw_match_under(const RtcwHudInput& in, RtcwHudOps& out) {
  if (!drawn(in) || match_over(in)) return;
  rtcw_put_zoom_flash(in, out);
  if (side_of(in) == kRtcwWatchers) {
    put_centred(out, kMiddle, 440, kRtcwBigShaded, rtcw_say("SPECTATOR"), kRtcwWhite);
    draw_crosshair(in, out);
    draw_looked_at(in, out);
  } else if (alive(in) || follows(in)) {
    draw_crosshair(in, out);
    draw_fuse(in, out);
    draw_looked_at(in, out);
    draw_taken(in, out);
  }
  against(Side::left, out, [&] { draw_chat(in, out); });
}

void rtcw_match_over(const RtcwHudInput& in, RtcwHudOps& out) {
  if (!drawn(in)) {
    if (in.player != nullptr && in.memory != nullptr) rtcw_put_cover(in, out);
    return;
  }
  const float board = rtcw_match_board_solid(in);
  if (match_over(in)) return rtcw_match_board(in, board, out);
  against(Side::left, out, [&] { draw_question(in, out); });
  const SideList list = side_list(in);
  against(Side::right, out, [&] { draw_side(in, list, out); });
  constexpr float kUnder = 2;
  rtcw_hud_corner(in, list.rows.empty() ? 0 : float(list.rows.size()) * kListCell + kUnder, out);
  if (board > 0) {
    rtcw_match_board(in, board, out);
  } else {
    draw_centre(in, out);
    against(Side::left, out, [&] { draw_follow(in, out); });
    draw_warmup(in, out);
    if (in.on.notices) draw_notices(in, list, out);
    if (in.on.compass) {
      const size_t first = out.size();
      draw_compass(in, out);
      if (in.over)
        for (size_t n = first; n < out.size(); ++n) out[n].at.y -= kRtcwOverLift;
    }
    draw_objective(in, out);
    against(Side::left, out, [&] { draw_clock(in, out); });
    if (in.on.watcher_help) draw_watcher_help(in, out);
    draw_waiting(in, out);
  }
  rtcw_put_cover(in, out);
}

}  // namespace shooters_edge::hud
