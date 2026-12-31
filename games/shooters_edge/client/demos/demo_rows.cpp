// A client recording's commands as samples, a track's samples as the net's rows (demo_rows.hpp).
//
// voice: agent (training rows are read by the bots lab and its tools: their errors land in the
// lab's report, never in front of a player)
//
// ge:summary demo_row_tracks' one pass over a client recording; rows_of_track's goals and views
// ge:keywords demo rows training-rows demo_row_tracks rows_of_track gerows segment goal
// ge:skill shooterbots replay bots
// ge:test tests/shooters_edge_demo_rows_test.cpp
#include "shooters_edge/client/demos/demo_rows.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <optional>

#include "core/deflate.hpp"
#include "core/inflate.hpp"
#include "core/libm/libm.hpp"
#include "core/prng.hpp"
#include "shooters_edge/bots/talk.hpp"
#include "shooters_edge/client/demos/demo_caption.hpp"

namespace shooters_edge::client {

namespace {

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;

// `to - from` in degrees, the short way round (-180..180].
float turn(float from, float to) {
  float d = to - from;
  while (d > 180) d -= 360;
  while (d <= -180) d += 360;
  return d;
}

int sign_of(int v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }

// The QuakeWorld item bit of each weapon slot 1..8 (axe, shotgun ... lightning gun).
constexpr int32_t kSlotItem[9] = {0, 4096, 1, 2, 4, 8, 16, 32, 64};

// The weapon slot an item bit names (0: none).
int slot_of_item(int32_t item) {
  for (int k = 1; k <= 8; ++k)
    if (item == kSlotItem[k]) return k;
  return 0;
}

// The weapon a fired command used: a weapon impulse in the same command switches first (a
// switch takes no time), else the one in hand; -1 when the recording does not say.
int fire_slot(int impulse, const int32_t (&stats)[kStatCount]) {
  if (impulse >= 1 && impulse <= 8) return impulse;
  const int k = slot_of_item(stats[kStatActiveWeapon]);
  return k > 0 ? k : -1;
}

// The places a recording shows by name: its items where they stand (by model, from their
// baselines) and the place names it carries (`//loc` lines). An item's word is the one people
// type for it (parse_say's: "ra", "mh", "quad").
struct ItemModel {
  std::string_view word, model;
  int skin;  // -1 any
};
constexpr ItemModel kItemModels[] = {
    {"quad", "progs/quaddama.mdl", -1}, {"pent", "progs/invulner.mdl", -1},
    {"ring", "progs/invisibl.mdl", -1}, {"ga", "progs/armor.mdl", 0},
    {"ya", "progs/armor.mdl", 1},       {"ra", "progs/armor.mdl", 2},
    {"rl", "progs/g_rock2.mdl", -1},    {"lg", "progs/g_light.mdl", -1},
    {"gl", "progs/g_rock.mdl", -1},     {"sng", "progs/g_nail2.mdl", -1},
    {"ng", "progs/g_nail.mdl", -1},     {"ssg", "progs/g_shot.mdl", -1},
    {"mh", "maps/b_bh100.bsp", -1}};

struct NamedSpot {
  std::string name;
  sh::Vec3f at;
  bool item = false;
};

std::vector<NamedSpot> named_spots(const DemoState& s, const std::vector<DemoEntity>& baselines,
                                   const sh::Locs& filed) {
  std::vector<NamedSpot> out;
  for (const DemoEntity& e : baselines) {
    if (e.model <= 0 || static_cast<size_t>(e.model) >= s.models.size()) continue;
    const std::string& model = s.models[static_cast<size_t>(e.model)];
    for (const ItemModel& m : kItemModels)
      if (model == m.model && (m.skin < 0 || m.skin == e.skin)) {
        out.push_back({std::string(m.word), e.origin, true});
        break;
      }
  }
  for (const sh::Loc& l : s.places.points) out.push_back({l.name, l.at, false});
  for (const sh::Loc& l : filed.points) out.push_back({l.name, l.at, false});
  return out;
}

// Lower case, letters and digits only ("RA-water" "rawater").
std::string fold_word(std::string_view w) {
  std::string out;
  for (const char c : w)
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
      out += c;
    else if (c >= 'A' && c <= 'Z')
      out += static_cast<char>(c - 'A' + 'a');
  return out;
}

// The words of a name or a phrase, folded (`fold_word`), split where it is not a letter or digit
// ("bridge-low" "bridge" "low").
std::vector<std::string> words_of(std::string_view text) {
  std::vector<std::string> out;
  std::string w;
  for (const char c : std::string(text) + " ") {
    const std::string f = fold_word(std::string_view(&c, 1));
    if (!f.empty()) {
      w += f;
    } else if (!w.empty()) {
      out.push_back(w);
      w.clear();
    }
  }
  return out;
}

// Where the place a line names is: its place word (else its item word) as a place name the
// recording carries (or the map's `.loc` file), else as an item, else an item's word it begins
// with ("rawater": the red armour's place), else one of its words as one part of a place's name
// or an item ("on bridge": "bridge-low"); of several, the one nearest `near`. False when none is.
bool find_said_place(const std::vector<NamedSpot>& spots, const sb::Said& said,
                     const sh::Vec3f& near, sh::Vec3f& out) {
  const std::string word = fold_word(said.loc.empty() ? said.item : said.loc);
  if (word.empty()) return false;
  const auto nearest = [&](auto&& match) {
    float best = -1;
    for (const NamedSpot& n : spots) {
      if (!match(n)) continue;
      const sh::Vec3f d = n.at - near;
      const float dd = sh::dot(d, d);
      if (best < 0 || dd < best) {
        best = dd;
        out = n.at;
      }
    }
    return best >= 0;
  };
  if (nearest([&](const NamedSpot& n) { return !n.item && fold_word(n.name) == word; }))
    return true;
  if (nearest([&](const NamedSpot& n) { return n.item && n.name == word; })) return true;
  // An item's word the place begins with ("rawater": the red armour's), or one of the other
  // words people use for an item ("megamid": the mega's; "666" the pentagram, "100h" the mega).
  struct Alias {
    std::string_view said, item;
  };
  static constexpr Alias kAliases[] = {{"mega", "mh"},     {"red", "ra"},       {"yellow", "ya"},
                                       {"green", "ga"},    {"lightning", "lg"}, {"rocket", "rl"},
                                       {"launcher", "rl"}, {"666", "pent"},     {"100h", "mh"}};
  std::string item;
  for (const Alias& a : kAliases)
    if (word.compare(0, a.said.size(), a.said) == 0) item = a.item;
  if (item.empty())
    for (const NamedSpot& n : spots)
      if (n.item && n.name.size() > item.size() && word.compare(0, n.name.size(), n.name) == 0)
        item = n.name;
  if (!item.empty() && nearest([&](const NamedSpot& n) { return n.item && n.name == item; }))
    return true;
  // One word of a longer phrase ("on bridge", "geno rl") as one part of a place's name ("bridge"
  // of "bridge-low") or as an item; the last word first (people put the place last).
  const std::vector<std::string> said_words = words_of(said.loc.empty() ? said.item : said.loc);
  for (auto w = said_words.rbegin(); w != said_words.rend(); ++w) {
    if (nearest([&](const NamedSpot& n) {
          if (n.item) return n.name == *w;
          for (const std::string& part : words_of(n.name))
            if (part == *w) return true;
          return false;
        }))
      return true;
  }
  return false;
}

// The team lines of a frame (prints at the chat level, "(name): text") his mates said, heard
// into `talk` at the frame's time; his own are what he decided, not what he was told. A line's
// place is looked for near the speaker when the recording shows him, else near the player.
void hear_team(const DemoState& s, const std::string& me, const std::vector<NamedSpot>& spots,
               sb::NetTalk& talk, RowRead& count) {
  for (const DemoPrint& p : s.prints) {
    if (p.level != 3) continue;
    const std::string text = plain_text(p.text);
    size_t at = 0;
    while (at < text.size()) {
      const size_t end = std::min(text.find('\n', at), text.size());
      std::string name, said;
      if (shooters_edge::bots::split_team_line(std::string_view(text).substr(at, end - at), name,
                                               said) &&
          name != me) {
        const sb::Said line = shooters_edge::bots::parse_say(said);
        sh::Vec3f near = s.player >= 0 && static_cast<size_t>(s.player) < s.players.size()
                             ? s.players[static_cast<size_t>(s.player)].origin
                             : sh::Vec3f{};
        for (size_t k = 0; k < s.players.size() && k < s.names.size(); ++k)
          if (s.players[k].present && plain_text(s.names[k]) == name) near = s.players[k].origin;
        sb::NetTalk::Spot spot;
        sh::Vec3f place;
        const bool placed = sb::net_spot_of(line, spot) && !(line.loc.empty() && line.item.empty());
        const bool found = placed && find_said_place(spots, line, near, place);
        ++count.lines;
        count.lines_placed += placed ? 1 : 0;
        count.lines_found += found ? 1 : 0;
        sb::net_hear(talk, line, s.time, found ? &place : nullptr);
      }
      at = end + 1;
    }
  }
}

sb::NetArms arms_of(const int32_t (&stats)[kStatCount]) {
  sb::NetArms a;
  a.known = true;
  for (int k = 2; k <= 8; ++k)
    if ((stats[kStatItems] & kSlotItem[k]) != 0) a.owned |= static_cast<uint8_t>(1u << (k - 2));
  a.shells = stats[kStatShells];
  a.nails = stats[kStatNails];
  a.rockets = stats[kStatRockets];
  a.cells = stats[kStatCells];
  a.health = stats[kStatHealth];
  a.armour = stats[kStatArmour];
  return a;
}

void put_u32(std::vector<uint8_t>& b, uint32_t v) {
  for (int i = 0; i < 4; ++i) b.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

size_t get_u32(std::span<const uint8_t> b, size_t at) {
  uint32_t v = 0;
  for (int i = 0; i < 4; ++i) v |= static_cast<uint32_t>(b[at + static_cast<size_t>(i)]) << (8 * i);
  return v;
}

// A server info key's value, any case of its name ("" when absent); `has` says whether it was.
std::string info(const DemoState& s, std::string_view key, bool* has = nullptr) {
  for (const auto& [k, v] : s.serverinfo) {
    if (k.size() != key.size()) continue;
    bool same = true;
    for (size_t i = 0; i < k.size() && same; ++i) same = (k[i] | 0x20) == (key[i] | 0x20);
    if (same) {
      if (has != nullptr) *has = true;
      return v;
    }
  }
  if (has != nullptr) *has = false;
  return {};
}

// `N min left` read as N (false for any other status).
bool minutes_left(const std::string& status, int& n) {
  const char* p = status.c_str();
  char* end = nullptr;
  const long v = std::strtol(p, &end, 10);
  if (end == p || std::string_view(end).substr(0, 9) != " min left") return false;
  n = static_cast<int>(v);
  return true;
}

}  // namespace

sb::NetArms arms_of_stats(const int32_t (&stats)[kStatCount]) { return arms_of(stats); }
int weapon_slot_of_stats(const int32_t (&stats)[kStatCount]) {
  return slot_of_item(stats[kStatActiveWeapon]);
}

sb::NetMatch match_of(const DemoState& s, int slot, MatchClock& clock) {
  sb::NetMatch m;
  if (clock.level_t < 0) clock.level_t = s.time;
  const bool teams = std::atoi(info(s, "teamplay").c_str()) != 0;
  // Each side's players and score: a team's name, or each player alone.
  std::map<std::string, std::pair<int, int>> sides;  // side -> (players, score)
  std::string mine;
  const size_t n = std::min(s.names.size(), s.frags.size());
  for (size_t i = 0; i < n; ++i) {
    if (s.names[i].empty() || (i < s.spectator.size() && s.spectator[i])) continue;
    const std::string side = teams ? "t:" + s.teams[i] : "p:" + std::to_string(i);
    auto& [players, score] = sides[side];
    players++;
    score += s.frags[i];
    if (static_cast<int>(i) == slot) mine = side;
  }
  int most = 0, players = 0;
  for (const auto& [side, v] : sides) {
    most = std::max(most, v.first);
    players += v.first;
  }
  if (teams && sides.size() >= 2)
    m.mode = most <= 1 ? sb::NetMode::duel : most == 2 ? sb::NetMode::two : sb::NetMode::four;
  else if (!teams && players >= 2)
    m.mode = players == 2 ? sb::NetMode::duel : sb::NetMode::ffa;
  if (!mine.empty() && sides.size() >= 2) {
    int best = 0;
    bool any = false;
    for (const auto& [side, v] : sides)
      if (side != mine && (!any || v.second > best)) {
        best = v.second;
        any = true;
      }
    m.scored = true;
    m.lead = sides[mine].second - best;
    // His own place among every player: how many have more frags, and the best other's.
    const int own = s.frags[static_cast<size_t>(slot)];
    int top = 0;
    bool other = false;
    for (size_t i = 0; i < n; ++i) {
      if (s.names[i].empty() || (i < s.spectator.size() && s.spectator[i])) continue;
      m.players++;
      if (static_cast<int>(i) == slot) continue;
      if (s.frags[i] > own) m.rank++;
      if (!other || s.frags[i] > top) top = s.frags[i];
      other = true;
    }
    m.own_lead = own - top;
  }
  // The clock.
  const double limit = 60.0 * std::atof(info(s, "timelimit").c_str());
  bool has_status = false;
  const std::string status = info(s, "status", &has_status);
  int left_min = 0;
  if (has_status) {
    if (minutes_left(status, left_min)) {
      // First seen running: it began N minutes short of the limit (a minute's change just now).
      if (clock.start < 0) clock.start = s.time - std::max(0.0, limit - 60.0 * left_min);
    } else {
      clock.start = -1;  // before the match (or after it)
    }
    clock.status = status;
  } else if (clock.start < 0) {
    clock.start = clock.level_t;
  }
  if (limit > 0 && clock.start >= 0) m.left_s = std::max(0.0, limit - (s.time - clock.start));
  return m;
}

bool demo_row_tracks(const Demo& opened, RowRead& out, std::string& error, const RowLocs& locs) {
  out = {};
  if (opened.state.format != DemoFormat::client) {
    error =
        "training rows are read off a client recording (it alone keeps the player's "
        "commands), and this is another format; next: name the multiplayer client's own "
        "recording of a game";
    return false;
  }
  Demo d = opened;
  int levels = -1;
  bool have_frame = false, have_cmd = false, cut = true;
  MatchClock clock;
  sb::NetMatch match;
  sb::NetTalk talk;
  std::vector<NamedSpot> spots;  // the level's named places, once its items are known
  size_t spotted = 0;  // the baselines the spots were made from (they come over several frames)
  sh::Locs filed;      // the level's `.loc` file's places (`locs`)
  std::string filed_map;
  sh::Vec3f origin, velocity, last_angles;
  double frame_t = 0;
  for (;;) {
    const DemoRead r = next_frame(d, error);
    if (r == DemoRead::error) return false;
    if (r == DemoRead::end) break;
    const DemoState& s = d.state;
    ++out.frames;
    out.seconds = s.time;
    if (s.levels != levels) {
      levels = s.levels;
      out.tracks.push_back({});
      out.tracks.back().map = s.map;
      have_frame = false;
      have_cmd = false;
      cut = true;
      clock = {};
      talk = {};
      spots.clear();
      spotted = 0;
    }
    if (locs && !s.map.empty() && s.map != filed_map) {
      filed = {};
      filed_map = s.map;
      locs(s.map, filed);
      spotted = SIZE_MAX;  // the spots again, with the file's places
    }
    if (d.baselines.size() != spotted && !s.models.empty()) {
      spots = named_spots(s, d.baselines, filed);
      spotted = d.baselines.size();
    }
    RowTrack& track = out.tracks.back();
    if (track.map.empty()) track.map = s.map;
    const size_t slot = static_cast<size_t>(s.player);
    if (slot < s.names.size() && !s.names[slot].empty()) out.player = s.names[slot];
    const bool own = slot < s.players.size() && s.players[slot].present;
    const sh::Vec3f now = own ? s.players[slot].origin : s.eye - sh::Vec3f{0, 0, s.view_height};
    const bool playing = !s.intermission && !s.following && !d.recorder_watches && !s.paused &&
                         s.velocity_read && s.stats[kStatHealth] > 0 && !s.map.empty() &&
                         (slot >= s.spectator.size() || !s.spectator[slot]);
    // The commands of this frame were sent on what the frame before showed.
    for (const DemoCmd& c : s.commands) {
      ++out.commands;
      if (have_frame && have_cmd && playing && c.msec > 0) {
        if (cut) {
          ++track.segments;
          cut = false;
        }
        RowSample m;
        m.t = c.time;
        m.origin = origin;
        m.velocity = velocity;
        m.pitch = last_angles.x;
        m.yaw = last_angles.y;
        const float dt = static_cast<float>(c.msec) * 0.001f;
        m.action.forward = sign_of(c.forward);
        m.action.side = sign_of(c.side);
        m.action.fire = (c.buttons & 1) != 0 ? fire_slot(c.impulse, s.stats) : 0;
        m.arms = arms_of(s.stats);
        m.action.jump = (c.buttons & 2) != 0;
        m.action.yaw_rate = turn(last_angles.y, c.angles.y) / dt;
        m.action.pitch_rate = turn(last_angles.x, c.angles.x) / dt;
        m.match = match;
        m.talk = talk;
        m.segment = track.segments - 1;
        track.samples.push_back(m);
      }
      last_angles = c.angles;
      have_cmd = true;
    }
    match = match_of(s, s.player, clock);
    hear_team(s, plain_text(out.player), spots, talk, out);
    if (!playing) {
      cut = true;
      have_frame = false;
      continue;
    }
    if (have_frame && (sh::length(now - origin) >= kRowTeleport || s.time - frame_t > kRowGapS))
      cut = true;
    origin = now;
    velocity = s.velocity;
    frame_t = s.time;
    have_frame = true;
  }
  return true;
}

namespace {

constexpr double kRadians = 3.14159265358979323846 / 180.0;

float drawn(ge::core::Rng& rng, float lo, float hi) {
  return static_cast<float>(ge::core::range(rng, lo, hi));
}

// `self` knocked off the way he was on, and `action` the answer that brings him back to where
// `back` has him `ahead` seconds on. False when the knock lands in a wall or a pit, or he is in
// the air, where no key brings him back.
bool knocked(const sh::MoveWorld& world, const RowSample& back, float ahead, ge::core::Rng& rng,
             sb::NetSelf& self, sb::NetAction& action) {
  constexpr float kStep = 24;  // a floor this much lower is one he fell off
  const auto floor_at = [&](sh::Vec3f at) {
    return sh::player_trace(world, at, at - sh::Vec3f{0, 0, kStep});
  };
  if (floor_at(self.origin).fraction >= 1) return false;
  const float side = drawn(rng, -kKnockAside, kKnockAside);
  const double round = ge::core::range(rng, 0, 180) * kRadians;
  const sh::Vec3f aside{static_cast<float>(ge::core::libm::cos(round)),
                        static_cast<float>(ge::core::libm::sin(round)), 0};
  const sh::HullTrace over = sh::player_trace(world, self.origin, self.origin + aside * side);
  if (over.startsolid) return false;
  const sh::HullTrace down = floor_at(over.endpos);
  if (down.fraction >= 1) return false;
  self.origin = down.endpos;
  self.yaw = turn(0, self.yaw + drawn(rng, -kKnockTurn, kKnockTurn));
  // Half of them held up too: against a wall, or standing where the person ran.
  if (ge::core::chance(rng, 0.5)) self.velocity = self.velocity * drawn(rng, 0, 1);
  const sh::Vec3f way = back.origin - self.origin;
  if (sh::length(sh::Vec3f{way.x, way.y, 0}) < 16) return false;  // he is there: nothing to teach
  action.yaw_rate = turn(self.yaw, back.yaw) / ahead;
  action.pitch_rate = turn(self.pitch, back.pitch) / ahead;
  action.fire = -1;
  // The keys as the view lies half way through the turn they are held over.
  const float view = self.yaw + action.yaw_rate * 0.5f * static_cast<float>(sb::kNetTurnS);
  const float lies = turn(view, static_cast<float>(ge::core::libm::atan2(way.y, way.x) / kRadians));
  const float off = lies < 0 ? -lies : lies;
  action.forward = off < 67.5f ? 1 : off > 112.5f ? -1 : 0;
  action.side = off < 22.5f || off > 157.5f ? 0 : lies < 0 ? 1 : -1;
  return true;
}

}  // namespace

void rows_of_track(const sh::MoveWorld& world, const RowTrack& track, RowSet& out, float least,
                   const RowKnock& knock) {
  ge::core::Rng rng = ge::core::make_rng(knock.seed);
  const std::vector<RowSample>& v = track.samples;
  size_t begin = 0;
  while (begin < v.size()) {
    size_t end = begin;
    while (end < v.size() && v[end].segment == v[begin].segment) ++end;
    if (v[end - 1].t - v[begin].t >= kRowLeastS) {
      size_t near = begin, far = begin, soon = begin, back = begin;  // each only ever moves on
      for (size_t i = begin; i < end; ++i) {
        while (soon + 1 < end && v[soon].t < v[i].t + sb::kNetTurnS) ++soon;
        const sb::NetAction& held = v[i].action;
        const sh::Vec3f flat{v[i].velocity.x, v[i].velocity.y, 0};
        if (held.forward == 0 && held.side == 0 && !held.jump && sh::length(flat) < kRowIdleSpeed)
          continue;
        if (v[i].sure < least) continue;
        near = std::max(near, i);
        far = std::max(far, i);
        while (near + 1 < end && sh::length(v[near].origin - v[i].origin) < sb::kNetGoalNear)
          ++near;
        while (far + 1 < end && sh::length(v[far].origin - v[i].origin) < sb::kNetGoalFar) ++far;
        sb::NetSelf self;
        self.origin = v[i].origin;
        self.velocity = v[i].velocity;
        self.yaw = v[i].yaw;
        self.pitch = v[i].pitch;
        self.goal_near = v[near].origin;
        self.goal_far = v[far].origin;
        self.match = v[i].match;
        self.arms = v[i].arms;
        self.talk = v[i].talk;
        self.now = v[i].t;
        const size_t at = out.views.size();
        out.views.resize(at + static_cast<size_t>(sb::kNetInputs));
        sb::net_view(world, self, std::span<float>(out.views).subspan(at));
        // The turn is read over the next `kNetTurnS`, not one command: a mouse moves in bursts,
        // and a single command's turn is mostly none.
        sb::NetAction action = v[i].action;
        if (soon > i && v[soon].t > v[i].t) {
          const float span = static_cast<float>(v[soon].t - v[i].t);
          action.yaw_rate = turn(v[i].yaw, v[soon].yaw) / span;
          action.pitch_rate = turn(v[i].pitch, v[soon].pitch) / span;
        }
        const sb::NetLabels l = sb::net_labels(action);
        for (int pick : l.pick) out.picks.push_back(static_cast<uint8_t>(pick));
        if (knock.share <= 0 || !ge::core::chance(rng, knock.share)) continue;
        while (back + 1 < end && v[back].t < v[i].t + kKnockAhead_s) ++back;
        const float ahead = static_cast<float>(v[back].t - v[i].t);
        if (ahead < 0.5f * static_cast<float>(kKnockAhead_s)) continue;  // the segment ends
        if (!knocked(world, v[back], ahead, rng, self, action)) continue;
        const auto on_from = [&](size_t from, float far_off) {
          while (from + 1 < end && sh::length(v[from].origin - self.origin) < far_off) ++from;
          return v[from].origin;
        };
        self.goal_near = on_from(i, sb::kNetGoalNear);
        self.goal_far = on_from(i, sb::kNetGoalFar);
        out.views.resize(out.views.size() + static_cast<size_t>(sb::kNetInputs));
        sb::net_view(world, self,
                     std::span<float>(out.views).last(static_cast<size_t>(sb::kNetInputs)));
        for (int pick : sb::net_labels(action).pick)
          out.picks.push_back(static_cast<uint8_t>(pick));
      }
    }
    begin = end;
  }
}

// `x` divided by 2^`s` (s >= 1), ties to the even quotient.
uint32_t shift_to_even(uint32_t x, int s) {
  const uint32_t below = x & ((1u << s) - 1), tie = 1u << (s - 1);
  const uint32_t q = x >> s;
  return q + ((below > tie || (below == tie && (q & 1u) != 0)) ? 1u : 0u);
}

uint16_t half_of(float v) {
  uint32_t bits = 0;
  std::memcpy(&bits, &v, 4);
  const auto top = static_cast<uint16_t>((bits >> 16) & 0x8000u);
  const uint32_t mag = bits & 0x7fffffffu;
  if (mag > 0x7f800000u) return static_cast<uint16_t>(top | 0x7e00u);   // not a number
  if (mag >= 0x47800000u) return static_cast<uint16_t>(top | 0x7c00u);  // past the halves' range
  if (mag >= 0x38800000u)  // a normal half: the exponent's bias moved, the 13 low bits rounded off
    return static_cast<uint16_t>(top | shift_to_even(mag - 0x38000000u, 13));
  const int biased = static_cast<int>(mag >> 23);
  if (biased < 102) return top;  // under half the smallest step: zero
  // A subnormal half counts steps of 2^-24: the full significand shifted down to them.
  return static_cast<uint16_t>(top | shift_to_even((mag & 0x7fffffu) | 0x800000u, 126 - biased));
}

float float_of_half(uint16_t h) {
  const uint32_t sign = static_cast<uint32_t>(h & 0x8000u) << 16;
  uint32_t exp = (h >> 10) & 0x1fu, man = h & 0x3ffu, f = 0;
  if (exp == 0x1fu) {
    f = sign | 0x7f800000u | (man << 13);
  } else if (exp != 0) {
    f = sign | ((exp - 15 + 127) << 23) | (man << 13);
  } else if (man == 0) {
    f = sign;
  } else {  // a subnormal half: normalised as a float
    int e = -14;
    while ((man & 0x400u) == 0) {
      man <<= 1;
      --e;
    }
    f = sign | (static_cast<uint32_t>(e + 127) << 23) | ((man & 0x3ffu) << 13);
  }
  float v = 0;
  std::memcpy(&v, &f, 4);
  return v;
}

std::vector<uint8_t> rows_header_of(uint32_t version, int inputs, std::span<const int> head_sizes) {
  std::vector<uint8_t> b = {'G', 'E', 'R', 'O', 'W', 'S', '2', 0};
  put_u32(b, version);
  put_u32(b, static_cast<uint32_t>(inputs));
  put_u32(b, static_cast<uint32_t>(head_sizes.size()));
  for (int size : head_sizes) put_u32(b, static_cast<uint32_t>(size));
  return b;
}

std::vector<uint8_t> rows_header() {
  return rows_header_of(sb::kNetViewVersion, sb::kNetInputs, sb::kNetHeadSizes);
}

void append_rows(const RowSet& rows, std::vector<uint8_t>& file) {
  append_rows_of(rows, sb::kNetInputs, sb::kNetHeads, file);
}

void append_rows_of(const RowSet& rows, int inputs, int head_count, std::vector<uint8_t>& file) {
  const size_t in = static_cast<size_t>(inputs), heads = static_cast<size_t>(head_count);
  const size_t n = rows.picks.size() / heads;
  std::vector<uint8_t> plain;
  for (size_t first = 0; first < n; first += kRowsBlock) {
    const size_t count = std::min(n - first, static_cast<size_t>(kRowsBlock));
    plain.assign(count * (2 * in + heads), 0);
    size_t at = 0;
    for (size_t i = 0; i < in; ++i) {
      for (size_t r = 0; r < count; ++r) {
        const uint16_t h = half_of(rows.views[(first + r) * in + i]);
        plain[at + r] = static_cast<uint8_t>(h);
        plain[at + count + r] = static_cast<uint8_t>(h >> 8);
      }
      at += 2 * count;
    }
    for (size_t h = 0; h < heads; ++h, at += count)
      for (size_t r = 0; r < count; ++r) plain[at + r] = rows.picks[(first + r) * heads + h];
    const std::vector<uint8_t> packed = ge::core::deflate_raw(plain);
    put_u32(file, static_cast<uint32_t>(count));
    put_u32(file, static_cast<uint32_t>(packed.size()));
    file.insert(file.end(), packed.begin(), packed.end());
  }
}

bool read_rows(std::span<const uint8_t> file, RowSet& out, std::string& error) {
  out = {};
  const size_t in = static_cast<size_t>(sb::kNetInputs), heads = static_cast<size_t>(sb::kNetHeads);
  const std::vector<uint8_t> head = rows_header();
  if (file.size() < head.size() || !std::equal(head.begin(), head.end(), file.begin())) {
    error =
        "not a rows file of this build's view (the magic GEROWS2 and view " +
        std::to_string(sb::kNetViewVersion) +
        "); next: read the recordings into rows again with this build (secli bots train --fresh)";
    return false;
  }
  size_t at = head.size();
  while (at < file.size()) {
    if (file.size() - at < 8) {
      error = "the rows file ends inside a block's header; next: write it again";
      return false;
    }
    const size_t count = get_u32(file, at), size = get_u32(file, at + 4);
    at += 8;
    if (count == 0 || count > static_cast<size_t>(kRowsBlock) || size > file.size() - at) {
      error = "a block of the rows file is damaged; next: write it again";
      return false;
    }
    const std::optional<std::vector<uint8_t>> unpacked =
        ge::core::inflate_raw(file.subspan(at, size), count * (2 * in + heads));
    if (!unpacked) {
      error = "a block of the rows file does not unpack whole; next: write it again";
      return false;
    }
    const std::vector<uint8_t>& plain = *unpacked;
    at += size;
    const size_t first = out.picks.size() / heads;
    out.views.resize((first + count) * in);
    out.picks.resize((first + count) * heads);
    size_t p = 0;
    for (size_t i = 0; i < in; ++i, p += 2 * count)
      for (size_t r = 0; r < count; ++r)
        out.views[(first + r) * in + i] =
            float_of_half(static_cast<uint16_t>(plain[p + r] | (plain[p + count + r] << 8)));
    for (size_t h = 0; h < heads; ++h, p += count)
      for (size_t r = 0; r < count; ++r) out.picks[(first + r) * heads + h] = plain[p + r];
  }
  return true;
}

}  // namespace shooters_edge::client
