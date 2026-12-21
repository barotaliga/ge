// A team of bots on any server (bot/squad/team.hpp).
//
// ge:summary A team of bots on any server: N fighters on N UDP clients of its game, a console
// ge:keywords bot-team bot_team_tick bot_team_command seat set-up ready death-line mount
// ge:skill bots net shooter
#include "bot/squad/team.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <memory>
#include <utility>
#include <vector>

#include "bot/brain/buttons.hpp"
#include "bot/brain/companion.hpp"
#include "bot/brain/foe_ledger.hpp"
#include "bot/brain/knowledge.hpp"
#include "bot/brain/map_nav.hpp"
#include "bot/brain/mind.hpp"
#include "bot/brain/packs.hpp"
#include "bot/brain/spam.hpp"
#include "core/num_text.hpp"
#include "progs/text.hpp"
#include "shooters_edge/bots/bot_table.hpp"
#include "shooters_edge/bots/command_pace.hpp"
#include "shooters_edge/bots/talk.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/locs.hpp"
#include "shooters_edge/net/chat_queries.hpp"
#include "shooters_edge/net/protocol.hpp"

namespace sb = ge::shooterbots;

namespace shooters_edge::net {

namespace {

// A nav's hash as 16 hex digits, for the line that says the map's nav was built.
std::string nav_hex(uint64_t h) {
  char b[17];
  std::snprintf(b, sizeof b, "%016llx", static_cast<unsigned long long>(h));
  return b;
}

namespace cl = ge::classic::content;
namespace pg = ge::progs;

constexpr double kHz = 1000.0 / bt::kPilotMsec;
constexpr int64_t kReadyAfterUs = 2000000;  // set up this long before it says `ready`

// The game folders mounted for reading the map and its place names: mounted once per game folder
// (the packs are read whole), and kept.
struct Mount {
  const cl::Profile* content = nullptr;  // the game's content row (null: the first's)
  std::string basedir, gamedir;
  bool open = false;
  cl::SearchPath files;
};

// The packs of the server's game folder mounted (once a folder), or null when none opens.
const cl::SearchPath* mounted(Mount& m, const std::string& gamedir) {
  if (m.basedir.empty()) return nullptr;
  if (!m.open || m.gamedir != gamedir) {
    std::string why;
    m.files = {};
    const cl::Profile& row = m.content != nullptr ? *m.content : cl::q1_profile();
    m.open = cl::open_game_dir(m.basedir, gamedir, m.files, why, row);
    // A server's game folder the player does not have (a match mod's): the multiplayer client's
    // folder every such server shares (where downloaded maps go) over the base game's, else the
    // base game's alone.
    if (!m.open && !row.multiplayer_dir.empty()) {
      m.files = {};
      m.open = cl::open_game_dir(m.basedir, std::string(row.multiplayer_dir), m.files, why, row);
    }
    if (!m.open) {
      m.files = {};
      m.open = cl::open_game_dir(m.basedir, "", m.files, why, row);
    }
    m.gamedir = gamedir;
  }
  return m.open ? &m.files : nullptr;
}

std::vector<uint8_t> read_from(Mount& m, const std::string& gamedir, const std::string& path) {
  std::vector<uint8_t> store;
  const cl::SearchPath* files = mounted(m, gamedir);
  if (files == nullptr) return store;
  const std::span<const uint8_t> got = cl::find_file(*files, path, store);
  return std::vector<uint8_t>(got.begin(), got.end());
}

// The mount every team shares across its bots' clients (one per team).
std::shared_ptr<Mount>& mount_of(const BotTeam& t) {
  static std::vector<std::pair<const BotTeam*, std::shared_ptr<Mount>>> mounts;
  for (auto& [team, m] : mounts)
    if (team == &t) return m;
  mounts.emplace_back(&t, std::make_shared<Mount>());
  return mounts.back().second;
}

void say(BotTeam& t, const std::string& line) { t.log.push_back(line); }

// A server's line as plain text: the coloured characters (bit 7) as their plain ones, the gold
// digits and brackets as digits and brackets.
std::string plain(const std::string& line) {
  std::string out;
  for (const char ch : line) {
    auto c = static_cast<unsigned char>(ch);
    if (c >= 0x92 && c <= 0x9b)
      c = static_cast<unsigned char>('0' + (c - 0x92));
    else if (c == 0x90)
      c = '[';
    else if (c == 0x91)
      c = ']';
    else if (c >= 0x80)
      c &= 0x7f;
    if (c >= 32 || c == '\n') out.push_back(static_cast<char>(c));
  }
  return out;
}

std::string stem_of(const std::string& file) {
  const size_t slash = file.rfind('/');
  std::string s = slash == std::string::npos ? file : file.substr(slash + 1);
  const size_t dot = s.rfind('.');
  return dot == std::string::npos ? s : s.substr(0, dot);
}

// The map the server named, loaded from the packs, its nav built off what a client is sent: the
// brush entities at their baselines (doors, plats and walls at rest, by the server's own entity
// numbers) and the map file's entity text for what is never sent (teleporters, pushes).
bool load_map(BotTeam& t, const SquadClient& c, const std::string& file) {
  t.map = file;
  t.map_error.clear();
  t.nav.reset();
  t.loaded.reset();
  t.round = sb::PartyRound();  // the new map's steps
  t.round_at = -1;
  t.plan_said = false;
  for (auto& s : t.seats) s->set_up = false;
  Mount& m = *mount_of(t);
  const std::string gamedir = c.gamedir();
  const std::vector<uint8_t> bytes =
      t.cfg.read_file ? t.cfg.read_file(gamedir, file) : read_from(m, gamedir, file);
  if (bytes.empty()) {
    t.map_error = "no " + file + " in " + t.cfg.basedir + " (game folder " + gamedir +
                  " over the base game's)";
    say(t, "bots: " + t.map_error);
    return false;
  }
  std::string error;
  const std::string name = stem_of(file);
  t.loaded = std::make_unique<SquadMap>();
  if (!read_squad_map(bytes, name, *t.loaded, error)) {
    t.loaded.reset();
    t.map_error = file + ": " + error;
    say(t, "bots: " + t.map_error);
    return false;
  }
  const std::unique_ptr<SquadMirror> rest = c.mirror();
  if (!rest->start(*t.loaded, error)) {
    t.map_error = error;
    say(t, "bots: " + t.map_error);
    return false;
  }
  rest->at_rest = true;
  rest->baselines = true;
  rest->update();
  auto nav = std::make_unique<TeamNav>();
  if (t.cfg.locs) {
    const std::string text = t.cfg.locs(name);
    if (!text.empty() && ge::classic::parse_locs(text, nav->given) > 0)
      nav->given.from = "the given file";
  } else if (m.open) {
    cl::open_locations(m.files, name, nav->given);
  }
  sb::NavSettings set;
  const bool coop = !t.cfg.coop.empty();
  if (coop && t.game->coop_nav != nullptr) t.game->coop_nav(set);
  set.client_view = true;
  if (t.game->nav_move != nullptr && !t.game->nav_move(c, nav->nav.move)) {
    t.map_error = file + "'s nav: the server has not said how its players move yet";
    say(t, "bots: " + t.map_error);
    return false;
  }
  nav->book = &t.game->book();
  sb::HotSpots hot;  // (`hotspam`, `hotjumps`) the server's hot file, when one is on this disk
  const std::string hot_file = t.cfg.hotspots.empty() ? "" : t.cfg.hotspots + "/" + name + ".hot";
  if (!hot_file.empty()) {
    std::ifstream in(hot_file, std::ios::binary);
    std::string why, text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (in && !sb::read_hotspots(text, hot, why)) say(t, "bots: " + hot_file + ": " + why);
    nav->nav.hot_tricks = sb::hot_tricks(hot);
  }
  if (!bt::build_map_nav(sb::BotView(rest->s), t.loaded->spec, t.game->book(),
                         coop ? t.game->coop_start_class : t.game->start_class, nav->nav, error,
                         set)) {
    t.map_error = file + "'s nav: " + error;
    say(t, "bots: " + t.map_error);
    return false;
  }
  if (!hot_file.empty()) {
    nav->hot_targets = sb::hot_spam_targets(hot);
    nav->hot_camps = sb::hot_camp_spots(hot);
    if (!nav->hot_targets.empty())
      say(t, "bots: " + std::to_string(nav->hot_targets.size()) + " hot spots and " +
                 std::to_string(nav->nav.hot_tricks_made.held) + " rocket jumps from " + hot_file);
  }
  t.nav = std::move(nav);
  t.maps++;
  say(t, "bots: on " + file + ": " + std::to_string(t.nav->nav.graph.nodes.size()) +
             " nav nodes, " + std::to_string(t.nav->nav.movers.size()) + " movers, " +
             std::to_string(t.nav->given.points.size()) + " place names (built in " +
             std::to_string(static_cast<int64_t>(t.nav->nav.build_ms)) + " ms, nav " +
             nav_hex(ge::shooterbots::nav_hash(t.nav->nav.graph)) + ")");
  return true;
}

// The rosters, one a side the server seated bots on, in slot order: made again when a bot's side
// is not the one its roster was made for (`force`: always).
void seat_sides(BotTeam& t, bool force) {
  bool moved = force;
  for (const auto& o : t.seats)
    if (o->set_up && o->c->team() != o->side) moved = true;
  if (!moved) return;
  t.team.name = t.cfg.team;
  t.team.members.clear();
  for (auto& side : t.sides) side->members.clear();
  for (auto& o : t.seats) {
    if (!o->set_up) continue;
    o->side = o->c->team();
    bt::Team* team = &t.team;
    if (!o->side.empty() && o->side != t.team.name) {
      team = nullptr;
      for (auto& side : t.sides)
        if (side->name == o->side) team = side.get();
      if (team == nullptr) {
        team = t.sides.emplace_back(std::make_unique<bt::Team>()).get();
        team->name = o->side;
      }
    }
    team->members.push_back(o->fighter.get());
    o->fighter->team = team;
  }
  t.team.say_gap_s = t.cfg.say_gap_s;
  bt::team_init(t.team);
  for (auto& side : t.sides) {
    side->say_gap_s = t.cfg.say_gap_s;
    bt::team_init(*side);
  }
}

void set_up(BotTeam& t, BotSeat& s) {
  const SquadClient& c = *s.c;
  std::string error;
  s.mirror = c.mirror();
  if (!s.mirror->start(*t.loaded, error)) {
    say(t, s.name + ": " + error);
    s.mirror.reset();
    return;
  }
  s.mirror->baselines = true;
  s.mirror->update();
  s.mirror->baselines = false;
  s.fighter = std::make_unique<bt::Fighter>();
  s.fighter->features = s.features;
  team_fighter_setup(*t.nav, *s.fighter, s.mirror->s, c.slot(), t.loaded->spec.entities.c_str(),
                     s.skill, s.traits, kHz, t.cfg.seed + 31u * static_cast<uint32_t>(s.index),
                     s.name, t.game->arsenal());
  s.fighter->bot.yaw = c.yaw();
  sb::net_pilot_init(s.fighter->bot.net, t.cfg.net,
                     t.cfg.seed + 977u * static_cast<uint32_t>(s.index));
  s.fighter->mind.where = t.cfg.where;
  s.warmup = {};
  s.warmup.rng = ge::core::make_rng(t.cfg.seed + 1409u * static_cast<uint32_t>(s.index + 1));
  if (t.game->fighter_setup != nullptr) t.game->fighter_setup(*s.fighter);
  if (!t.cfg.coop.empty()) {  // a companion waits in the water for a parked lift
    s.fighter->bot.pilot.pilot.set.swim_waits = true;
    if (t.nav->nav.swim.leading > 0) s.fighter->swim = &t.nav->nav.swim;
    // The exits' boxes (from the map file's brushes: a client is sent no brush model's bounds).
    sb::exits_init(*s.fighter, t.nav->nav.graph, s.mirror->s, t.loaded->spec.entities.c_str(),
                   &t.loaded->spec);
  }
  s.work.reset();
  if (t.cfg.coop == "helper") {
    s.work = std::make_unique<sb::PartyWork>();
    sb::party_work_init(*s.work, *s.fighter, t.nav->nav, s.mirror->s, t.loaded->spec);
  }
  s.set_up = true;
  s.reset = false;
  s.said_ready = false;
  s.level = c.level();
  s.heard = c.prints().size();
  s.fighter->voiced = t.cfg.voice;
  s.side.clear();
  seat_sides(t, true);
  if (t.nav->plan_made && !t.plan_said) {
    t.plan_said = true;
    std::string text = bt::plan_text(t.nav->plan, s.fighter->items);
    say(t, "goals: " + std::to_string(t.nav->goals.size()) +
               " on the map (the se-team lab lists them)");
    for (size_t at = 0; at < text.size();) {
      const size_t nl = text.find('\n', at);
      say(t, "plan: " + text.substr(at, nl - at));
      at = nl == std::string::npos ? text.size() : nl + 1;
    }
  }
  say(t, s.name + ": set up on " + t.map + " in slot " + std::to_string(c.slot()) + ", " +
             std::to_string(s.fighter->items.size()) + " items known of");
}

// A bot ready to think: on the map it was set up on.
bool thinking(const BotSeat& s) {
  return s.set_up && !s.reset && s.level == s.c->level() && s.mirror && s.fighter;
}

// THE SHARED BRAIN: what bot `s` knows of the enemy, its mates know at once, as news rather than
// as a sound (a sound draws a bot to it: across the map that is a chase it would never choose).
// Each foe in its sight is where the mates' minds place the enemy, the nearest one to each mate;
// its ledger of a foe's body, arms and powers is theirs wherever it is the newer. Their aim still
// turns to a foe only once they see him.
void share_sight(BotTeam& t, const BotSeat& s) {
  const bt::Fighter& f = *s.fighter;
  for (auto& o : t.seats) {
    if (o.get() == &s || !thinking(*o) || o->fighter->team != f.team) continue;
    bt::Fighter& m = *o->fighter;
    const double now = o->mirror->s.sv.time;
    const sh::Vec3f me = o->mirror->s.sv.edicts[static_cast<size_t>(o->c->slot()) + 1].origin;
    float best = -1;
    for (const sb::Contact& c : f.bot.senses.contacts) {
      if (!c.visible || c.ent < 1) continue;
      const sh::Vec3f at{static_cast<float>(c.seen.x), static_cast<float>(c.seen.y),
                         static_cast<float>(c.seen.z)};
      const sh::Vec3f d{at.x - me.x, at.y - me.y, at.z - me.z};
      const float d2 = d.x * d.x + d.y * d.y + d.z * d.z;
      if (best < 0 || d2 < best) {
        best = d2;
        m.mind.enemy_at = at;
        m.mind.enemy_t = now;
      }
    }
    const size_t n = std::min(f.foes.size(), m.foes.size());
    for (size_t e = 0; e < n; e++)
      if (f.foes[e].t > m.foes[e].t) m.foes[e] = f.foes[e];
  }
}

// The voice's lines said by now, each heard by every bot but its speaker.
void voice_heard(BotTeam& t) {
  std::vector<sebot::brain::VoiceTalk> heard;
  sebot::brain::voice_tick(t.voice, static_cast<double>(t.now_us) / 1e6, heard);
  for (const sebot::brain::VoiceTalk& h : heard) {
    const bt::Team* side = nullptr;  // the speaker's: the voice reaches only its own side
    for (const auto& o : t.seats)
      if (o->index == h.seat && o->fighter) side = o->fighter->team;
    for (auto& o : t.seats)
      if (o->index != h.seat && thinking(*o) && o->fighter->team == side)
        bt::mind_hear(*o->fighter, h.from, h.text, o->mirror->s.sv.time, h.has_at ? &h.at : nullptr,
                      true);
  }
}

// A player's chat line that asks every client what it is (`f_version`, `f_server`, ...) is
// answered as the game's own client answers it, at once and at most once in
// kQueryAnswerEvery_s: a bot is never the one client in the game that stays quiet.
void answer_query(BotTeam& t, BotSeat& s, const std::string& print, double now) {
  namespace sn = shooters_edge::net;
  SquadClient& c = *s.c;
  for (int i = 0; i < 32; i++) {
    if (i == c.slot() || !c.present(i)) continue;
    const std::string who = c.name_of(i);
    if (who.empty() || print.size() <= who.size() + 2 || print.compare(0, who.size(), who) != 0 ||
        print.compare(who.size(), 2, ": ") != 0)
      continue;
    const sn::ChatQuery q = sn::chat_query(std::string_view(print).substr(who.size() + 2));
    if (q == sn::ChatQuery::none) return;
    double& last = s.answered_at[static_cast<size_t>(q)];
    if (now - last < sn::kQueryAnswerEvery_s) return;
    last = now;
    // The game's own defaults: its server as joined, the beam's smoothing at 1.
    const std::string line = sn::chat_query_answer(q, t.cfg.server, 1);
    if (!line.empty()) c.command(line);
    return;
  }
}

// The slots on the bot's own team, as its client's user infos say (people too). A bot that joined
// with no team plays a free for all (a duel, a rocket arena's line): its only friend is itself.
uint32_t friends_of(const SquadClient& c) {
  uint32_t bits = 0;
  const std::string ours = c.team();
  if (ours.empty()) return c.slot() >= 0 ? 1u << static_cast<uint32_t>(c.slot()) : 0u;
  for (int i = 0; i < 32; i++)
    if (c.present(i) && c.team_of(i) == ours) bits |= 1u << static_cast<uint32_t>(i);
  return bits;
}

// A companion's leader: the lowest slot on the map that is none of the squad's own (-1: none yet).
int coop_leader(const BotTeam& t, const SquadClient& c) {
  for (int i = 0; i < 32; i++) {
    if (!c.present(i)) continue;
    bool ours = false;
    for (const auto& o : t.seats) ours = ours || (o->c && o->c->slot() == i);
    if (!ours) return i;
  }
  return -1;
}

// (`pinned`) Held fast: its keys down for kPinned_s and the server moving it not a unit (q2ctf1's
// swinging door opened into a bot rounding a mate, his own touch held it open, and he stood in
// its leaf 40 s until shot). A new start, as a person stuck in the map takes one.
constexpr double kPinned_s = 5;
constexpr float kPinnedMove = 1;
bool pinned(BotSeat& s, sh::Vec3f at, const sh::MoveCmd& cmd, int health, double now) {
  const sh::Vec3f d = at - s.pinned_at;
  const bool still = d.x * d.x + d.y * d.y + d.z * d.z <= kPinnedMove * kPinnedMove;
  if (health <= 0 || (cmd.forward == 0 && cmd.side == 0) || !still || s.pinned_since < 0 ||
      now < s.pinned_since) {
    s.pinned_at = at;
    s.pinned_since = now;
    return false;
  }
  if (now - s.pinned_since < kPinned_s) return false;
  s.pinned_since = -1;  // one new start a hold
  return true;
}

// The helpers' round for this tick, once for the squad (party.hpp): the people are every player
// who is none of its seats, the helpers its seats with a way through.
void helper_round(BotTeam& t, const BotSeat& s) {
  if (t.round_at == t.now_us) return;
  t.round_at = t.now_us;
  std::array<bool, sh::kMaxClients> bot{};
  std::array<sb::WayThrough*, sh::kMaxClients> helpers{};
  for (const auto& o : t.seats) {
    const int slot = o->c ? o->c->slot() : -1;
    if (slot < 0 || slot >= sh::kMaxClients) continue;
    bot[static_cast<size_t>(slot)] = true;
    if (o->set_up && o->work) helpers[static_cast<size_t>(slot)] = &o->work->way;
  }
  sb::party_round(t.round, &t.nav->nav, s.mirror->s, bot, helpers);
}

sh::MoveCmd brain(BotTeam& t, BotSeat& s) {
  SquadClient& c = *s.c;
  if (!thinking(s)) return {};
  bt::Fighter& f = *s.fighter;
  s.mirror->update();
  f.ctf = &s.mirror->ctf;
  const int me = c.slot() + 1;  // its entity
  if (t.cfg.coop.empty()) {
    f.bot.senses.friends = friends_of(c);
  } else if (s.work) {           // a helper: the party's split, then its plan
    f.bot.senses.friends = ~0u;  // in a campaign every player is a friend
    helper_round(t, s);
    sb::party_work_plan(*s.work, f, t.nav->nav, s.mirror->s, me, s.mirror->s.sv.time,
                        t.round.people);
  } else {  // an escort: once its leader is on the map, by his side; what heals left to people
    f.bot.senses.friends = ~0u;
    if (f.escort.leader < 0) {
      const int leader = coop_leader(t, c);
      if (leader >= 0) bt::escort_init(f, s.mirror->s, c.slot(), leader);
    }
    helper_round(t, s);
    sb::party_leave_items(f, s.mirror->s, me, t.round.people);
  }
  if (f.team != nullptr) f.team->friends = f.bot.senses.friends;
  const std::vector<std::string>& prints = c.prints();
  for (; s.heard < prints.size(); s.heard++) {
    std::string who, words;
    if (bt::split_team_line(prints[s.heard], who, words)) {
      // Read like any player reads the team's lines, a squad mate's too: the keys are quicker
      // than speech, and the voice brings the same news later with its exact point.
      bt::mind_hear(f, who, words, s.mirror->s.sv.time);
    } else {
      answer_query(t, s, prints[s.heard], static_cast<double>(t.now_us) / 1e6);
      bt::mind_obituary(f, plain(prints[s.heard]), s.mirror->s.sv.time);
    }
    bt::packs_obituary(f, s.mirror->s, plain(prints[s.heard]), s.mirror->s.sv.time);
    sebot::brain::arena_print(s.arena, prints[s.heard]);
    bt::key_obituary(f, s.mirror->s, plain(prints[s.heard]), s.mirror->s.sv.time);
  }
  // Its shots led on the round trip; hitscan not, where the server rewinds it.
  f.bot.lag_s = static_cast<float>(c.latency());  // live: the server's answers, smoothed
  f.bot.rewound = c.rewound();
  f.hurt_from = s.mirror->hurt_from;  // the hits its client was told of
  const std::vector<std::string>& centres = c.centres();
  for (; s.arena_centred < centres.size(); s.arena_centred++)
    sebot::brain::arena_centre(s.arena, centres[s.arena_centred]);
  f.arena_round = s.arena.phase == sebot::brain::ArenaPhase::fight;
  // A lobby's warmup is a show: laps, hops, rocket jumps. A campaign's helper has work to do.
  const bool warms = t.cfg.coop.empty() && !s.arena.arena && c.lobby_waits();
  const sh::Edict& self = s.mirror->s.sv.edicts[static_cast<size_t>(me)];
  const auto health = static_cast<float>(c.health());
  sebot::brain::warmup_plan(s.warmup, f, self.origin, health, warms, s.mirror->s.sv.time);
  sh::MoveCmd cmd = bt::fighter_command(f, s.mirror->s, c.slot(), bt::kPilotMsec);
  sebot::brain::warmup_command(s.warmup, f, self.origin,
                               (static_cast<int>(self.flags) & sh::kFlagOnGround) != 0, health,
                               s.mirror->s.sv.time, bt::kPilotMsec, cmd);
  // A rocket arena's line and countdown: waiting unseen, then no shot before the round is on.
  sebot::brain::arena_command(s.arena, cmd);
  if (s.arena.phase != s.arena_said) {
    s.arena_said = s.arena.phase;
    say(t, s.name + ": arena " + sebot::brain::arena_phase_name(s.arena.phase));
  }
  if (s.work) {  // the way bot's command after the fighter's; stuck with no way out, a new start
    sb::party_work_command(*s.work, f, t.nav->nav, s.mirror->s, me, s.mirror->s.sv.time,
                           t.round.people, cmd);
    if (sb::party_stranded(s.work->strand, f, t.nav->nav, s.mirror->s, me, s.mirror->s.sv.time,
                           t.round.people))
      c.command("kill");
  }
  if (pinned(s, s.mirror->s.sv.edicts[static_cast<size_t>(me)].origin, cmd, c.health(),
             s.mirror->s.sv.time))
    c.command("kill");
  if (s.impulse != 0) {  // one asked for at the console goes before the fighter's own
    cmd.impulse = static_cast<uint8_t>(s.impulse);
    s.impulse = 0;
  }
  // Said, spoken and shared only with mates: a lone player's team line reaches nobody, on a game
  // whose teams are looks (Quake II) a deathmatch's `say_team` is said to everyone, and the bots
  // of one squad in a deathmatch are each other's foes.
  const uint32_t mates = f.bot.senses.friends & ~(c.slot() >= 0 ? 1u << c.slot() : 0u);
  if (mates != 0)
    for (const std::string& line : f.outbox) c.command("say_team \"" + line + "\"");
  f.outbox.clear();
  const double now_s = static_cast<double>(t.now_us) / 1e6;
  if (mates != 0)
    for (bt::VoiceLine& l : f.voice_out)
      sebot::brain::voice_say(t.voice, {s.index, s.name, std::move(l.text), l.at, l.has_at, 0},
                              now_s);
  f.voice_out.clear();
  if (t.cfg.shared_brain && mates != 0) share_sight(t, s);
  s.commands++;
  return cmd;
}

bool seat_command(BotTeam& t, BotSeat& s, const std::string& line) {
  pg::Words w;
  pg::tokenize_words(line.c_str(), w);
  const std::string cmd = pg::word(w, 0), arg = pg::word(w, 1);
  if (cmd.empty()) return true;
  std::string error;
  if (cmd == "skill") {
    sb::AimSkill k;
    if (!aim_skill_named(arg, k)) {
      say(t,
          s.name + ": I don't know the skill '" + arg + "' (expert, average, novice or perfect)");
      return false;
    }
    s.skill = k;
    s.traits = sb::traits_of(k, sb::temper_of(s.traits));
    s.reset = true;
  } else if (cmd == "temper") {
    sb::Temper tp;
    if (!sb::temper_of(arg, tp)) {
      say(t,
          s.name + ": I don't know the temperament '" + arg + "' (aggressive, balanced or coward)");
      return false;
    }
    s.traits = sb::traits_of(s.skill, tp);
    s.reset = true;
  } else if (cmd == "traits") {
    if (!sb::apply_traits(arg, s.traits, error)) {
      say(t, s.name + ": " + error);
      return false;
    }
    s.reset = true;
  } else if (cmd == "impulse") {
    // A key a player has bound to an impulse: the number rides on the bot's next command, as a
    // mod's own menu or admin commands are reached (the game's rules read it, not the server).
    const int n = std::atoi(arg.c_str());
    if (n < 1 || n > 255) {
      say(t, s.name + ": an impulse is a number from 1 to 255");
      return false;
    }
    s.impulse = n;
    say(t, s.name + ": impulse " + std::to_string(n) + " on its next command");
    return true;
  } else if (cmd == "features") {
    // The rest of the line: "features -dodge, +rj" as well as "features -dodge,+rj".
    const size_t at = line.find("features") + 8;
    if (!sb::apply_features(line.substr(at), s.features, error)) {
      say(t, s.name + ": " + error);
      return false;
    }
    s.reset = true;
  } else if (cmd == "status") {
    say(t, s.name + ": " + sb::aim_skill_name(s.skill) + " " + sb::traits_text(s.traits) +
               " features " + sb::features_text(s.features));
    return true;
  } else if (cmd == "why") {
    // What the bot's feet are doing and why, the last command's: a standstill read off a live
    // match without a build of its own.
    if (!s.fighter) {
      say(t, s.name + ": not in the game yet");
      return true;
    }
    const sb::Pilot& p = s.fighter->bot.pilot.pilot;
    std::string movers;
    for (const sb::NavMover& m : s.fighter->bot.pilot.now)
      movers += " " + std::to_string(m.ent) + "@" + std::to_string(int(m.absmin.z)) + ".." +
                std::to_string(int(m.absmax.z));
    std::string leg;
    if (p.k + 1 < p.route.size()) {
      const sh::Vec3f a = p.g->nodes[static_cast<size_t>(p.route[p.k])].origin;
      const sh::Vec3f b = p.g->nodes[static_cast<size_t>(p.route[p.k + 1])].origin;
      leg = "; leg " + std::to_string(int(a.x)) + "," + std::to_string(int(a.y)) + "," +
            std::to_string(int(a.z)) + " to " + std::to_string(int(b.x)) + "," +
            std::to_string(int(b.y)) + "," + std::to_string(int(b.z));
    }
    say(t,
        s.name + ": " + sb::pilot_mode_name(p.mode) + ", " + p.because + leg + "; movers" + movers);
    return true;
  } else {
    bool trait = false;
    for (size_t i = 0; i < sb::kTraits; i++)
      trait |= cmd == sb::trait_name(static_cast<sb::Trait>(i));
    if (trait) {
      if (!sb::apply_traits(cmd + "=" + arg, s.traits, error)) {
        say(t, s.name + ": " + error);
        return false;
      }
      s.reset = true;
    } else {
      // Anything else is the bot's console line to the server (`ready`, `break`, `say hi`).
      if (cmd == "ready" || cmd == "break") s.said_ready = true;
      s.c->command(line);
      return true;
    }
  }
  say(t, s.name + ": " + line + " (set up again on its next tick)");
  return true;
}

}  // namespace

void team_score(const SquadClient& c, int& ours, int& theirs) {
  ours = theirs = 0;
  const std::string team = c.team();
  for (int i = 0; i < 32; i++) {
    if (!c.present(i) || c.spectator(i)) continue;
    (c.team_of(i) == team ? ours : theirs) += c.frags(i);
  }
}

bool bot_team_locs_from(BotTeamConfig& cfg, const std::string& folder) {
  auto files = std::make_shared<cl::SearchPath>();
  std::string why;
  const cl::Profile* row = cfg.game != nullptr ? cl::find_profile(cfg.game->content) : nullptr;
  if (folder.empty() || cfg.basedir.empty() ||
      !cl::open_game_dir(cfg.basedir, folder, *files, why,
                         row != nullptr ? *row : cl::q1_profile()))
    return false;
  cfg.locs = [files](const std::string& map) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> f = cl::find_file(*files, "locs/" + map + ".loc", store);
    return std::string(f.begin(), f.end());
  };
  return true;
}

bool aim_skill_named(std::string_view name, sb::AimSkill& out) {
  if (name == "expert" || name == "e")
    out = sb::AimSkill::expert;
  else if (name == "average" || name == "a")
    out = sb::AimSkill::average;
  else if (name == "novice" || name == "n")
    out = sb::AimSkill::novice;
  else if (name == "perfect" || name == "p")
    out = sb::AimSkill::perfect;
  else
    return false;
  return true;
}

bool bot_team_start(BotTeam& t, const BotTeamConfig& cfg, std::string& error) {
  t.cfg = cfg;
  t.game = cfg.game;
  if (t.game == nullptr || t.game->join == nullptr) {
    error = "bots: no game given to play (BotTeamConfig::game: a bot module's SquadGame)";
    return false;
  }
  std::string text = cfg.server;
  if (text.find(':') == std::string::npos) text += ":" + std::to_string(t.game->port);
  if (cfg.address) {
    t.server = *cfg.address;
  } else if (!gn::parse_address(text, t.server)) {
    error = "bots: '" + cfg.server +
            "' is not host:port (such as 127.0.0.1:" + std::to_string(t.game->port) + ")";
    return false;
  }
  if (cfg.bots < 1 || cfg.bots > 16) {
    error = "bots: " + std::to_string(cfg.bots) + " bots; there can be 1 to 16";
    return false;
  }
  std::shared_ptr<Mount> mount = mount_of(t);
  *mount = Mount{};  // a team made where an earlier one stood starts with no packs mounted
  mount->basedir = cfg.basedir;
  mount->content = cl::find_profile(t.game->content);
  for (int k = 0; k < cfg.bots; k++) {
    auto s = std::make_unique<BotSeat>();
    s->index = k;
    s->name = static_cast<size_t>(k) < cfg.names.size() ? cfg.names[static_cast<size_t>(k)]
                                                        : cfg.name_prefix + std::to_string(k + 1);
    const std::string& sk = cfg.skills.empty()
                                ? std::string("average")
                                : cfg.skills[static_cast<size_t>(k) % cfg.skills.size()];
    if (!aim_skill_named(sk, s->skill)) {
      error = "bots: unknown skill '" + sk + "' (expert, average, novice or perfect)";
      return false;
    }
    s->traits = sb::traits_of(s->skill, sb::Temper::balanced);
    if (!cfg.traits.empty() &&
        !sb::apply_traits(cfg.traits[static_cast<size_t>(k) % cfg.traits.size()], s->traits, error))
      return false;
    s->features = sb::features_of(s->skill);
    if (*t.game->features != '\0' && !sb::apply_features(t.game->features, s->features, error))
      return false;
    if (!cfg.features.empty() &&
        !sb::apply_features(cfg.features[static_cast<size_t>(k) % cfg.features.size()], s->features,
                            error)) {
      error.insert(0, "bots: " + s->name + ": ");
      return false;
    }
    if (cfg.open ? !cfg.open(s->transport, k, error)
                 : !gn::open_udp_transport(s->transport, gn::ipv4(0, 0, 0, 0, 0), &error)) {
      std::string why = "bots: ";
      why += s->name;
      why += "'s socket did not open: ";
      why += error;
      error = std::move(why);
      return false;
    }
    SeatJoin j;
    j.transport = &s->transport;
    j.server = t.server;
    j.name = s->name;
    j.team = cfg.team;
    j.colour = cfg.colour;
    j.qport = static_cast<uint16_t>(cfg.first_qport + k);
    j.seed = k + 1;
    j.record = !cfg.out.empty();
    if (cfg.read_file)
      j.read_file = cfg.read_file;
    else
      j.read_file = [mount](const std::string& gamedir, const std::string& path) {
        return read_from(*mount, gamedir, path);
      };
    if (!cfg.read_file)
      j.packs = [mount](const std::string& gamedir) -> const ge::vfs::SearchPath* {
        const cl::SearchPath* files = mounted(*mount, gamedir);
        return files != nullptr ? &files->vfs : nullptr;
      };
    BotSeat* sp = s.get();
    BotTeam* tp = &t;
    j.brain = [tp, sp] { return brain(*tp, *sp); };
    s->c = t.game->join(j);
    t.seats.push_back(std::move(s));
  }
  t.leader = bot_team_most_experienced(t);
  say(t, "bots: " + std::to_string(cfg.bots) + " joining " + text + " as team " + cfg.team);
  return true;
}

void bot_team_tick(BotTeam& t, int64_t now_us) {
  t.now_us = now_us;
  t.ticks++;
  for (auto& s : t.seats) s->c->tick(now_us);
  seat_sides(t, false);
  if (t.cfg.voice) voice_heard(t);
  // The server's lines, once (the first bot's client hears everything said to all).
  if (!t.seats.empty()) {
    BotSeat& first = *t.seats[0];
    const std::vector<std::string>& prints = first.c->prints();
    for (; first.printed < prints.size(); first.printed++) {
      std::string line = plain(prints[first.printed]);
      while (!line.empty() && line.back() == '\n') line.pop_back();
      say(t, line);
    }
  }
  for (auto& sp : t.seats) {
    BotSeat& s = *sp;
    const SquadClient& c = *s.c;
    if (c.stage() == ClientStage::dropped) {
      if (s.set_up || !s.reset) say(t, s.name + ": dropped: " + c.refused());
      s.set_up = false;
      s.reset = true;  // said once
      continue;
    }
    if (!c.in_game()) continue;
    const std::string file = c.map_file();
    if (file != t.map && !load_map(t, c, file)) continue;
    if (!t.nav) continue;
    if (!s.set_up || s.reset || s.level != c.level()) {
      set_up(t, s);
      s.printed = c.prints().size();
      s.commands = 0;
      continue;
    }
    // A death: what it was doing, read back by cause after the match.
    const int health = c.health();
    if (s.last_health > 0 && health <= 0 && s.fighter && s.mirror) {
      const bt::Fighter& f = *s.fighter;
      const sh::Edict& me = s.mirror->s.sv.edicts[static_cast<size_t>(c.slot()) + 1];
      const double tn = s.mirror->s.sv.time;
      std::string goal = "-";
      if (f.goal_item >= 0 && static_cast<size_t>(f.goal_item) < f.items.size())
        goal = bt::item_call(f.items[static_cast<size_t>(f.goal_item)]);
      std::string diving = "-";
      if (f.diving >= 0 && static_cast<size_t>(f.diving) < f.items.size())
        diving = bt::item_call(f.items[static_cast<size_t>(f.diving)]);
      s.deaths++;
      std::string line = "death " + s.name + " at ";
      line += f.locs ? ge::classic::loc_name_at(*f.locs, me.origin) : "?";
      line += " (" + ge::core::num::to_fixed(me.origin.x, 0) + " ";
      line += ge::core::num::to_fixed(me.origin.y, 0) + " ";
      line += ge::core::num::to_fixed(me.origin.z, 0) + "): ";
      line += bt::fight_mode_name(f.mode);
      line += "/";
      line += bt::role_name(f.role);
      line += " goal " + goal + " water " + std::to_string(me.waterlevel) + " under ";
      line += f.under_since >= 0 ? ge::core::num::to_fixed(tn - f.under_since, 1) : "0";
      line += " s diving " + diving;
      if (f.swimming) line += " swimming-out";
      if (f.lost_to >= 0) line += " lost";
      say(t, line);
    }
    s.last_health = health;
    // Ready only in a lobby's warmup: a server with no lobby has no `ready` and answers it as a
    // bad command.
    if (t.cfg.ready && !s.said_ready && s.commands * bt::kPilotMsec * 1000 >= kReadyAfterUs &&
        s.c->lobby_waits()) {
      s.c->command("ready");
      s.said_ready = true;
      say(t, s.name + ": ready");
    }
  }
}

int bot_team_most_experienced(const BotTeam& t) {
  int best = 0;
  int best_score = -1;
  for (size_t k = 0; k < t.seats.size(); k++) {
    const BotSeat& s = *t.seats[k];
    const int rank = s.skill == sb::AimSkill::perfect   ? 3
                     : s.skill == sb::AimSkill::expert  ? 2
                     : s.skill == sb::AimSkill::average ? 1
                                                        : 0;
    int score = rank * 1000;
    for (const uint8_t v : s.traits.v) score += v;
    if (score > best_score) best_score = score, best = static_cast<int>(k);
  }
  return best;
}

void bot_team_command(BotTeam& t, const std::string& line_in) {
  std::string line = line_in;
  while (!line.empty() && (line[0] == '/' || line[0] == ' ')) line.erase(0, 1);
  while (!line.empty() && (line.back() == '\n' || line.back() == '\r' || line.back() == ' '))
    line.pop_back();
  if (line.empty()) return;
  if (line == "report" || line == "status") {
    say(t, bot_team_report(t));
    return;
  }
  if (line.rfind("paths", 0) == 0) {
    t.cfg.paths = line.size() < 7 || line[6] != '0';
    say(t, std::string("bots: paths ") + (t.cfg.paths ? "drawn" : "hidden"));
    return;
  }
  if (line.rfind("leader ", 0) == 0) {
    const int n = std::atoi(line.c_str() + 7);
    if (n < 1 || n > static_cast<int>(t.seats.size())) {
      say(t, "bots: there is no bot" + std::to_string(n) + " to lead (leader 1 to leader " +
                 std::to_string(t.seats.size()) + ")");
      return;
    }
    t.leader = n - 1;
    say(t, "bots: " + t.seats[static_cast<size_t>(t.leader)]->name + " leads");
    return;
  }
  if (line.rfind("plan ", 0) == 0) {
    std::string words = line.substr(5);
    if (words.size() >= 2 && words.front() == '"' && words.back() == '"')
      words = words.substr(1, words.size() - 2);
    const bt::Said said = bt::parse_say(words);
    if (said.kind != bt::SayKind::plan) {
      say(t, "bots: '" + words +
                 "' is not a plan I know (try: plan lets take quad, plan camp ra and rl, plan free "
                 "play)");
      return;
    }
    if (t.seats.empty()) return;
    BotSeat& lead = *t.seats[static_cast<size_t>(t.leader) % t.seats.size()];
    lead.c->command("say_team \"" + words + "\"");
    if (lead.fighter && lead.mirror)
      bt::mind_take_plan(*lead.fighter, said, lead.mirror->s.sv.time);
    say(t, "bots: " + lead.name + " leads: " + bt::plan_name(said.plan) + " " + said.item +
               (said.item2.empty() ? "" : " " + said.item2));
    return;
  }
  if (line.rfind("autoready", 0) == 0) {
    t.cfg.ready = line.size() < 11 || line[10] != '0';
    say(t, std::string("bots: autoready ") + (t.cfg.ready ? "on" : "off"));
    return;
  }
  // `bot<N> <line>`: one bot's.
  if (line.rfind("bot", 0) == 0 && line.size() > 3 && line[3] >= '1' && line[3] <= '9') {
    size_t at = 3;
    int n = 0;
    while (at < line.size() && line[at] >= '0' && line[at] <= '9') n = n * 10 + (line[at++] - '0');
    if (at < line.size() && line[at] == ' ') {
      if (n < 1 || n > static_cast<int>(t.seats.size())) {
        say(t, "bots: there is no bot" + std::to_string(n) + " (bot1 to bot" +
                   std::to_string(t.seats.size()) + ")");
        return;
      }
      seat_command(t, *t.seats[static_cast<size_t>(n - 1)], line.substr(at + 1));
      return;
    }
  }
  for (auto& s : t.seats) seat_command(t, *s, line);
}

bool bot_team_stop(BotTeam& t, std::string& error) {
  for (auto& s : t.seats) s->c->command(t.game->leave);
  for (int i = 0; i < 3; i++)
    for (auto& s : t.seats) s->c->tick(t.now_us + static_cast<int64_t>(i + 1) * 13000);
  if (t.cfg.out.empty()) return true;
  for (auto& s : t.seats) {
    const std::vector<uint8_t> bytes = s->c->recording();
    const std::string path = t.cfg.out + "/" + s->name + ".demo";
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    if (!out) {
      error = "bots: could not write " + path + " (does the folder " + t.cfg.out + " exist?)";
      return false;
    }
  }
  std::ofstream team(t.cfg.out + "/team.txt");
  for (const bt::TeamLine& l : t.team.log)
    team << ge::core::num::to_fixed(l.t, 1) << " " << l.slot << " " << l.text << "\n";
  std::ofstream lines(t.cfg.out + "/log.txt");
  for (const std::string& l : t.log) lines << l << "\n";
  return true;
}

std::string bot_team_report(const BotTeam& t) {
  std::string r;
  int ours = 0, theirs = 0;
  if (!t.seats.empty()) {
    team_score(*t.seats[0]->c, ours, theirs);
  }
  r += "team " + t.cfg.team + " on " + (t.map.empty() ? std::string("no map yet") : t.map) +
       ": frags " + std::to_string(ours) + " to " + std::to_string(theirs) + "\n";
  if (t.cfg.voice) {
    const sebot::brain::VoiceStats& v = t.voice.stats;
    r += "  voice: " + std::to_string(v.said) + " said, " + std::to_string(v.dropped) +
         " dropped stale, " + std::to_string(v.repeats) + " repeats, busy " +
         std::to_string(static_cast<int>(v.busy_s)) + " s\n";
  }
  for (const auto& sp : t.seats) {
    const BotSeat& s = *sp;
    const SquadClient& c = *s.c;
    r += "  " + s.name + " (" + sb::aim_skill_name(s.skill) + ") ";
    if (!s.set_up || !s.fighter) {
      r += std::string(client_stage_name(c.stage())) +
           (c.refused().empty() ? std::string() : ": " + c.refused()) + "\n";
      continue;
    }
    const bt::Fighter& f = *s.fighter;
    const sh::Vec3f at = s.mirror->s.sv.edicts[static_cast<size_t>(c.slot()) + 1].origin;
    std::string goal = "-";
    if (f.goal_item >= 0 && static_cast<size_t>(f.goal_item) < f.items.size())
      goal = bt::item_call(f.items[static_cast<size_t>(f.goal_item)]);
    r += "h" + std::to_string(c.health()) + " a" + std::to_string(c.armour()) + " " +
         bt::fight_mode_name(f.mode) + "/" + bt::role_name(f.role) +
         (f.ctf != nullptr && f.ctf->on ? std::string(" ctf ") + sb::ctf_role_name(f.ctf_role)
                                        : std::string()) +
         " goal " + goal + " at " +
         (f.locs ? ge::classic::loc_name_at(*f.locs, at) : std::string("?")) + " frags " +
         std::to_string(c.frags(c.slot()));
    if (const sebot::brain::WarmupShow& w = s.warmup; w.laps + w.play_jumps + w.back_hops > 0) {
      r += " warm-up: " + std::to_string(w.laps) + " laps, " + std::to_string(w.play_jumps) +
           " rocket jumps for fun, " + std::to_string(f.bot.pilot.pilot.stats.rocket_jumps) +
           " of the map's, " + std::to_string(w.back_hops) + " back hops";
    }
    r += "\n";
  }
  return r;
}

}  // namespace shooters_edge::net
