// LAB `se-rtcw-campaign`: Return to Castle Wolfenstein's single player campaign under our rules,
// as far as they reach. Today: every map's level scripts (`maps/<map>.script` for its scripted
// entities, `maps/<map>.ai` for its cast) read through the module's reader, every block of every
// file read as its entity would read it, and every block's `spawn` event run on the module's
// script run against a host that finishes each game action at once and hands each `trigger` to
// the block it names, so the chains the level starts with are walked. The table says, a map,
// how many blocks, events and actions its files hold, the faults found and the actions the spawn
// events reached; a second table counts each action across the campaign (what the rules must do,
// most used first). Then every map's entity lump (`maps/<map>.bsp`) is spawned by the module's
// spawn table for the campaign: a third table says, a map, how many blocks it has, how many spawn,
// how many are items, how many carry a level script and how many of those find their block in the
// map's script, how many the campaign leaves out, how many free themselves as they spawn (editor
// marks, lights, unused path corners), how many have no class (named in the notes), and how many
// commands their script blocks hold and how many of those cannot run: they name something the map
// lacks or miss a word the game needs (each named in the notes with its file and line). The
// shipped scripts hold a few such commands in branches the maps never take. With the maps' bot
// maps there too (`maps/<map>_b0.aas`, `_b1.aas`: the small box's and the large box's), every
// marker goto in a character's block (`gotomarker`, `walktomarker`, `crouchtomarker`) is tried
// once from where the character spawns: the table counts, a map, the gotos, those whose marker the
// map lacks and those the bot library finds a first move for. Their route caches (`_b0.rcd`,
// `_b1.rcd`) are taken when made for the bot map, and for every character the first point of the
// route from the player's start towards it that it sees is looked for: what it faces when it hears
// the player there and cannot get to the noise. So is where it would hide from a player standing at
// the start and from where it would attack one, by the route cache's sight alone. Counted too are
// the characters that run, while they fight, from the player's flamethrower and from a lit grenade
// in its hand, and the script events that hear of a danger first. The orders that name a weapon or
// its rounds are counted, and each whose name no item has is noted. Each character wears its figure
// from the packs (`models/players/<name>/wolfanim.cfg` and `.script`): the figures read, the
// characters whose figure answers a hit, a death, a grenade's kick, a roll and a dive, those
// with a monster's close attack (a swing, a kick) and those of them whose figure lacks its clip,
// and the clips the scripts order of them, each that no clip answers noted. Each map's campaign
// also runs in an empty space for its first seconds, then every scene order its scripts hold is
// carried out once (se_rtcw_campaign_scenes.hpp). The characters that take the player's orders and
// the doorways with places to wait are counted (se_rtcw_campaign_company.hpp), and the mounted guns
// with the orders to take them (se_rtcw_campaign_guns.hpp).
//
// The team game's maps (`maps/mp_*`) are left out: their scripts use the multiplayer release's
// own actions, which come with its rules.
//
// `--content` is a `.pk3` or a directory of them (read in name order, a later pack's file over an
// earlier one's); with none, the fixture: a small entity and cast script written here. The packs
// stay on the player's disk: the report names files and counts, never their text.
//
// ge:summary Lab: Return to Castle Wolfenstein's campaign under our rules
// ge:summary (level scripts read and run)
// ge:keywords lab rtcw campaign level-script ai-script script-run spawn-event action-counts
// ge:skill shooter labs
// ge:test tests/rtcw_script_test.cpp
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "brush/read.hpp"
#include "gen3/aas_cache.hpp"
#include "gen3/aas_route.hpp"
#include "gen3/bot_seen_route.hpp"
#include "gen3/bot_spots.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/rtcw/labs/se_rtcw_campaign_alerts.hpp"
#include "shooters_edge/rtcw/labs/se_rtcw_campaign_company.hpp"
#include "shooters_edge/rtcw/labs/se_rtcw_campaign_guns.hpp"
#include "shooters_edge/rtcw/labs/se_rtcw_campaign_scenes.hpp"
#include "shooters_edge/rtcw/server/rtcw_body_anims.hpp"
#include "shooters_edge/rtcw/server/rtcw_campaign.hpp"
#include "shooters_edge/rtcw/server/rtcw_cast.hpp"
#include "shooters_edge/rtcw/server/rtcw_cast_arms.hpp"
#include "shooters_edge/rtcw/server/rtcw_cast_danger.hpp"
#include "shooters_edge/rtcw/server/rtcw_cast_harm.hpp"
#include "shooters_edge/rtcw/server/rtcw_cast_move.hpp"
#include "shooters_edge/rtcw/server/rtcw_script.hpp"
#include "shooters_edge/rtcw/server/rtcw_script_entity.hpp"
#include "shooters_edge/rtcw/server/rtcw_script_run.hpp"
#include "shooters_edge/rtcw/server/rtcw_spawn.hpp"
#include "vfs/zip.hpp"

namespace {

namespace lab = ge::lab;
namespace fs = std::filesystem;
namespace sv = shooters_edge::server;

std::string lower(std::string s) {
  for (char& c : s) c = char(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
  return s;
}

bool ends_with(const std::string& s, const std::string& end) {
  return s.size() >= end.size() && s.compare(s.size() - end.size(), end.size(), end) == 0;
}

// The script files by lower-case path, and each map's entity lump by `maps/<map>.ents`.
using Files = std::map<std::string, std::string>;

// A map file's entity lump (the first lump of the third generation's header), or "".
std::string entity_lump(const std::vector<uint8_t>& bsp) {
  auto word = [&](size_t at) {
    return at + 4 <= bsp.size() ? uint32_t(bsp[at]) | uint32_t(bsp[at + 1]) << 8 |
                                      uint32_t(bsp[at + 2]) << 16 | uint32_t(bsp[at + 3]) << 24
                                : 0u;
  };
  const uint32_t offset = word(8), length = word(12);
  if (bsp.size() < 16 || offset > bsp.size() || length > bsp.size() - offset) return {};
  std::string text(bsp.begin() + offset, bsp.begin() + offset + length);
  const size_t nul = text.find('\0');
  if (nul != std::string::npos) text.resize(nul);
  return text;
}

bool load(lab::Lab& l, const std::string& content, Files& files) {
  std::vector<fs::path> packs;
  std::error_code ec;
  if (fs::is_directory(content, ec)) {
    for (const auto& e : fs::directory_iterator(content, ec))
      if (e.is_regular_file() && lower(e.path().extension().string()) == ".pk3")
        packs.push_back(e.path());
    std::sort(packs.begin(), packs.end());
  } else {
    packs.emplace_back(content);
  }
  if (packs.empty()) {
    l.fail("se-rtcw-campaign: no .pk3 in " + content,
           "next: point --content at the game's main folder");
    return false;
  }
  for (const fs::path& p : packs) {
    std::ifstream in(p, std::ios::binary);
    const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in),
                                     std::istreambuf_iterator<char>()};
    ge::vfs::Zip zip;
    std::string error;
    if (bytes.empty() || !ge::vfs::read_zip(bytes, &zip, &error)) {
      l.fail("se-rtcw-campaign: " + p.string() + " does not read as a zip: " + error,
             "next: check the pack is whole");
      return false;
    }
    for (const ge::vfs::ZipEntry& e : zip.entries) {
      const std::string path = lower(e.name);
      const bool bsp = ends_with(path, ".bsp");
      const bool figure = path.rfind("models/players/", 0) == 0 &&
                          (ends_with(path, "/wolfanim.cfg") || ends_with(path, "/wolfanim.script"));
      if ((!figure && path.rfind("maps/", 0) != 0) ||
          (!figure && !ends_with(path, ".script") && !ends_with(path, ".ai") && !bsp &&
           !ends_with(path, ".aas") && !ends_with(path, ".rcd")))
        continue;
      if (path.rfind("maps/mp_", 0) == 0)
        continue;  // the team game's maps: their own actions (M77i)
      std::vector<uint8_t> file;
      if (!ge::vfs::zip_unpack(bytes, e, &file, &error)) {
        l.note("not unpacked: " + e.name + ": " + error);
        continue;
      }
      if (bsp) {
        files[path.substr(0, path.size() - 4) + ".ents"] = entity_lump(file);
      } else {
        files[path] = std::string(file.begin(), file.end());
      }
    }
  }
  return true;
}

void fixture(Files& files) {
  files["maps/fixture.script"] = R"(door
{
	spawn
	{
		accum 0 set 1
		trigger player opened
	}
	trigger shut
	{
		playsound sound/doors/shut.wav
	}
}
)";
  files["maps/fixture.ai"] = R"(player
{
	spawn
	{
		objectivesneeded 1
		mu_start sound/music/fixture 500
	}
	trigger opened
	{
		trigger door shut
		objectivemet 1
	}
}
nazi1
{
	attributes
	{
		aim_skill 0.4
	}
	spawn
	{
		giveweapon weapon_mp40
		wait 1000
		runtomarker spot1
	}
}
)";
}

// A map's scripts loaded for the walk: every block of both files as a script with its run.
struct Level {
  std::vector<sv::RtcwScript> scripts;
  std::map<std::string, std::vector<size_t>> by_name;  // lower-case name -> scripts (casts first)
  std::map<std::string, int> actions_reached;          // action name -> times run
  int64_t steps = 0;
};

// The walk's host: game actions finish at once and are counted; `trigger` reaches the named
// block's `trigger` event; a wait or a move holds (the walk runs only the spawn frame). Game
// actions that would stop a chain (a counter the game sets, a door that is not there yet) all
// pass here, so triggers can fan out without end: a chain stops 8 triggers deep and a map's walk
// at kStepsMost actions, and the table says when it did. A trigger that changed the run it stands
// in stops it there, as in the game.
constexpr int64_t kStepsMost = 200000;
struct WalkHost {
  Level& level;
  std::vector<std::string>& faults;
  ge::core::Rng random = ge::core::make_rng(1);
  int depth = 0;

  bool held() const { return false; }
  bool loading() const { return false; }
  bool act(sv::RtcwScript& s, const sv::RtcwScriptAction& a) {
    if (level.steps >= kStepsMost) return false;
    ++level.steps;
    ++level.actions_reached[std::string(sv::rtcw_script_action_name(s.kind, a.op))];
    const bool trigger = s.kind == sv::RtcwScriptKind::kEntity
                             ? a.op == static_cast<uint8_t>(sv::RtcwEntityAction::kTrigger)
                             : a.op == static_cast<uint8_t>(sv::RtcwCastAction::kTrigger);
    const bool moving = s.kind == sv::RtcwScriptKind::kCast
                            ? a.op <= static_cast<uint8_t>(sv::RtcwCastAction::kFollowCast)
                            : a.op == static_cast<uint8_t>(sv::RtcwEntityAction::kGotoMarker);
    const bool waiting = s.kind == sv::RtcwScriptKind::kCast &&
                         a.op == static_cast<uint8_t>(sv::RtcwCastAction::kWait);
    if (moving || waiting) return false;
    if (trigger && a.words.size() >= 2 && depth < 8) {
      // A cast of that name first, then a scripted entity (the order the game looks them up in).
      const auto found = level.by_name.find(lower(a.words[0]));
      if (found != level.by_name.end() && !found->second.empty()) {
        sv::RtcwScript& t = level.scripts[found->second.front()];
        const uint8_t ev = t.kind == sv::RtcwScriptKind::kCast
                               ? static_cast<uint8_t>(sv::RtcwCastEvent::kTrigger)
                               : static_cast<uint8_t>(sv::RtcwEntityEvent::kTrigger);
        const int32_t id_before = s.status.run.run_id;
        ++depth;
        sv::rtcw_script_event(t, ev, a.words[1], 0, *this);
        --depth;
        return sv::rtcw_script_trigger_done(s, id_before, &t == &s,
                                            t.kind == sv::RtcwScriptKind::kCast);
      }
    }
    return true;
  }
  void carry_on(sv::RtcwScript&) {}
  void stop_moving(sv::RtcwScript&) {}
  ge::core::Rng& rng() { return random; }
  void fault(std::string f) { faults.push_back(std::move(f)); }
};

// Every map's entity lump spawned for the campaign, checked against its script's blocks.
// A map's bot maps read on first use, with a bot library over each.
// Each with its route cache when the map has one made for it.
struct BotWorlds {
  std::array<std::unique_ptr<ge::gen3::Aas>, 2> aas;
  std::array<std::unique_ptr<ge::gen3::BotLib>, 2> lib;
  std::array<std::unique_ptr<ge::gen3::AasCache>, 2> routes;
  std::array<bool, 2> tried{};
};

ge::gen3::BotLib* world(BotWorlds& w, const Files& files, const std::string& stem, size_t i,
                        lab::Lab& l) {
  if (!w.tried[i]) {
    w.tried[i] = true;
    const auto f = files.find("maps/" + stem + (i == 0 ? "_b0.aas" : "_b1.aas"));
    if (f == files.end()) return nullptr;
    auto aas = std::make_unique<ge::gen3::Aas>();
    std::string error;
    const auto* bytes = reinterpret_cast<const uint8_t*>(f->second.data());
    if (!ge::gen3::aas_read({bytes, f->second.size()}, *aas, error)) {
      l.note(f->first + " does not read: " + error);
      return nullptr;
    }
    w.lib[i] =
        std::make_unique<ge::gen3::BotLib>(ge::gen3::bot_lib(*aas, ge::gen3::bot_settings()));
    const auto r = files.find("maps/" + stem + (i == 0 ? "_b0.rcd" : "_b1.rcd"));
    if (r != files.end()) {
      auto cache = std::make_unique<ge::gen3::AasCache>();
      const auto* cb = reinterpret_cast<const uint8_t*>(r->second.data());
      if (ge::gen3::aas_cache_read({cb, r->second.size()}, *cache, error) &&
          ge::gen3::aas_cache_fits(*cache, *aas, true, error))
        w.routes[i] = std::move(cache);
      else
        l.note(r->first + " is not taken: " + error);
    }
    w.aas[i] = std::move(aas);
  }
  return w.lib[i].get();
}

// How far above its spawner a character is seated (the maps sink spawners into the floor).
constexpr float kSeatRise = 9;

// The first point of the route from the player's start towards each character's spawn that the
// character sees: what it looks at when it hears the player there and cannot get to it.
struct SeenTally {
  int64_t caches = 0, asked = 0, routed = 0, found = 0;
  int64_t hides = 0, attacks = 0;  // with a place to hide from the start, and to attack it from
};

void try_first_seen(const sv::RtcwSpLevel& level, const sv::RtcwSpEntity& e,
                    const sv::RtcwCastSetup& cast, BotWorlds& worlds, const Files& files,
                    const std::string& stem, lab::Lab& l, SeenTally& tally) {
  const auto start =
      std::find_if(level.entities.begin(), level.entities.end(),
                   [](const sv::RtcwSpEntity& p) { return p.class_name == "info_player_start"; });
  if (start == level.entities.end()) return;
  const size_t i = ge::classic::rtcw_cast_row(cast.character).large ? 1 : 0;
  ge::gen3::BotLib* lib = world(worlds, files, stem, i, l);
  if (lib == nullptr || worlds.routes[i] == nullptr) return;
  ++tally.asked;
  const ge::shooter::Vec3f from{start->origin[0], start->origin[1], start->origin[2]};
  const ge::shooter::Vec3f viewer{e.origin[0], e.origin[1], e.origin[2] + kSeatRise};
  const int32_t area = ge::gen3::bot_way_area(*lib, from);
  const int32_t goal = ge::gen3::bot_way_area(*lib, viewer);
  int32_t time = 0, way = 0;
  if (area != 0 && goal != 0 &&
      (area == goal ||
       ge::gen3::aas_route(lib->routes, area, &from, goal, sv::rtcw_cast_ways(), time, way)))
    ++tally.routed;
  ge::shooter::Vec3f at;
  if (ge::gen3::bot_first_seen(
          *lib, *worlds.routes[i], {start->origin[0], start->origin[1], start->origin[2]},
          {e.origin[0], e.origin[1], e.origin[2] + kSeatRise}, sv::rtcw_cast_ways(), at))
    ++tally.found;
  constexpr float kSpotWithin = 512;
  ge::gen3::BotHideWork hide;
  ge::gen3::BotAttackWork attack;
  if (ge::gen3::bot_hiding_area(*lib, *worlds.routes[i],
                                {.self = viewer, .enemy = from, .allowed = sv::rtcw_cast_ways()},
                                hide, at) != 0)
    ++tally.hides;
  if (ge::gen3::bot_attack_spot(*lib, *worlds.routes[i],
                                {.self = viewer,
                                 .centre = viewer,
                                 .enemy = from,
                                 .range = kSpotWithin,
                                 .allowed = sv::rtcw_cast_ways()},
                                attack, at) != 0)
    ++tally.attacks;
}

// Who runs from the player's flamethrower and from a grenade about to burst, while it fights, and
// how many scripts hear of a danger first.
struct FearTally {
  int64_t flames = 0, grenades = 0, hears = 0;
};

void try_fears(const sv::RtcwCastSetup& cast, const sv::RtcwScriptBlock* block, FearTally& tally) {
  using A = ge::classic::RtcwCastAttribute;
  constexpr int32_t kNow = 1000;
  constexpr float kApart = 200;
  sv::RtcwWary who;
  who.tactical = cast.attributes[static_cast<size_t>(A::kTactical)];
  who.aggression = cast.attributes[static_cast<size_t>(A::kAggression)];
  who.state = ge::classic::RtcwCastState::kCombat;
  who.flame_proof = (cast.flags & ge::classic::kRtcwCastFlameProof) != 0;
  who.origin = {kApart, 0, 0};
  who.of_client = true;
  who.seen_at = kNow;
  sv::RtcwThreat flames;
  sv::rtcw_cast_carried({.weapon = ge::classic::kRtcwWeaponFlamethrower}, flames);
  flames.aim = {1, 0, 0};
  tally.flames += sv::rtcw_cast_fears(flames, who, {}, kNow) ? 1 : 0;
  sv::RtcwThreat grenade;
  sv::rtcw_cast_carried({.weapon = ge::classic::kRtcwWeaponGrenadePineapple, .fuse_ms = 1},
                        grenade);
  grenade.aim = {1, 0, 0};
  tally.grenades += sv::rtcw_cast_fears(grenade, who, {}, kNow) ? 1 : 0;
  if (block == nullptr) return;
  tally.hears +=
      std::count_if(block->events.begin(), block->events.end(), [](const sv::RtcwScriptEvent& ev) {
        return ev.kind == static_cast<uint8_t>(sv::RtcwCastEvent::kAvoidDanger);
      });
}

// Who carries grenades to flush an enemy out with, and who is trained to kick one back.
struct GrenadeTally {
  int64_t carry = 0, kick = 0;

  void add(const sv::RtcwCastSetup& cast) {
    carry += std::ranges::any_of(
        cast.weapons, [](const sv::RtcwCastWeapon& w) { return sv::rtcw_cast_grenade(w.weapon); });
    kick += (cast.flags & ge::classic::kRtcwCastCatchesGrenades) != 0 ? 1 : 0;
  }
};

// What each character does when a hit kills it, and how many scripts answer a hurt or a death.
struct DeathTally {
  int64_t rises = 0, drops = 0, targets = 0, pains = 0, deaths = 0;
};

void try_death(const sv::RtcwSpEntity& e, const sv::RtcwCastSetup& cast,
               const sv::RtcwScriptBlock* block, ge::core::Rng& rng, DeathTally& tally) {
  constexpr int32_t kTake = 10;
  sv::RtcwLife life;
  life.last = cast.no_revive;
  sv::RtcwFatal hit;
  hit.character = cast.character;
  hit.now = 1;
  hit.take = kTake;
  tally.rises += sv::rtcw_cast_falls(life, hit, rng).fall == sv::RtcwFall::kWaits ? 1 : 0;
  ge::classic::RtcwPlayerState ps;
  for (const sv::RtcwCastWeapon& w : cast.weapons) {
    const auto n = static_cast<int32_t>(w.weapon);
    ps.weapons[n / 32] |= static_cast<int32_t>(1U << (n % 32));
  }
  sv::rtcw_cast_arms_give(ps, cast);
  const auto dropped = [&](const sv::RtcwCastWeapon& w) {
    return sv::rtcw_cast_dropped(cast.character, ps, static_cast<int32_t>(w.weapon)) != 0;
  };
  tally.drops += std::any_of(cast.weapons.begin(), cast.weapons.end(), dropped) ? 1 : 0;
  tally.targets += e.target.empty() ? 0 : 1;
  if (block == nullptr) return;
  using Event = sv::RtcwCastEvent;
  for (const sv::RtcwScriptEvent& ev : block->events) {
    const auto kind = static_cast<Event>(ev.kind);
    tally.pains += kind == Event::kPain || kind == Event::kPainEnemy ? 1 : 0;
    tally.deaths += kind == Event::kDeath || kind == Event::kFakeDeath ? 1 : 0;
  }
}

// The figures the characters wear, what each can do, and the clips the scripts order of them.
struct FigureTally {
  sv::RtcwBodyAnims anims;
  int64_t read = 0, pain = 0, death = 0, kick = 0, roll = 0, dive = 0;  // characters
  int64_t clips = 0, no_clip = 0;                                       // orders
  int64_t strikes = 0, no_strike = 0;  // characters' close attacks, and those without a clip
  int64_t powers = 0, no_power = 0;    // their attacks from afar the same
};

bool read_figure(void* ctx, const std::string& path, std::string& text) {
  const auto& files = *static_cast<const Files*>(ctx);
  const auto f = files.find(path);
  if (f == files.end()) return false;
  text = f->second;
  return true;
}

// Whether the figure worn plays the clip of its character's close attack with `weapon`; the third
// answer, none, when that is no close attack.
enum class Strike : uint8_t { kNone, kPlays, kMissing };
Strike plays_strike(sv::RtcwBodyAnims& anims, ge::classic::RtcwCastCharacter who, int32_t weapon) {
  using Move = ge::classic::RtcwCastAttack;
  constexpr int32_t kSwings = 5;
  ge::classic::RtcwPlayerState ps;
  ps.client = 1;
  const Move move = sv::rtcw_cast_attack_of(who, weapon);
  if (move == Move::kBlackGuardKick) {
    int32_t ms = 0;
    return sv::rtcw_anims_clip(anims, ps, "kick", ge::classic::kRtcwPartBoth, ms)
               ? Strike::kPlays
               : Strike::kMissing;
  }
  if (move != Move::kZombieMelee && move != Move::kWarriorMelee && move != Move::kHelgaMelee)
    return Strike::kNone;
  sv::rtcw_anims_tell(anims, 1, ge::classic::kRtcwCondWeapons, weapon);
  sv::rtcw_anims_event(anims, ps, ge::classic::kRtcwEventFireWeapon, false, true);
  const int32_t n = sv::rtcw_anims_clip_past(anims, ps, "attack1");
  return ps.torso_timer > 0 && n >= 0 && n < kSwings ? Strike::kPlays : Strike::kMissing;
}

// Whether the figure worn plays the clips of its character's attack from afar with `weapon`.
Strike plays_power(sv::RtcwBodyAnims& anims, ge::classic::RtcwCastCharacter who, int32_t weapon) {
  using Move = ge::classic::RtcwCastAttack;
  ge::classic::RtcwPlayerState ps;
  ps.client = 1;
  const Move move = sv::rtcw_cast_attack_of(who, weapon);
  const auto plays = [&](std::string_view clip, int8_t part) {
    int32_t ms = 0;
    return sv::rtcw_anims_clip(anims, ps, clip, part, ms);
  };
  const auto answer = [](bool all) { return all ? Strike::kPlays : Strike::kMissing; };
  switch (move) {
    case Move::kZombieFlame:
      return answer(plays("both_attack1", ge::classic::kRtcwPartBoth));
    case Move::kLoperLeap:
      return answer(plays("legs_extra3", ge::classic::kRtcwPartLegs) &&
                    plays("legs_extra4", ge::classic::kRtcwPartLegs));
    case Move::kLoperZap:
      return answer(plays("legs_extra5", ge::classic::kRtcwPartLegs));
    case Move::kHeinrichMelee: {
      bool all = true;
      for (const std::string_view clip : {"attack2", "attack3", "attack7", "attack8", "attack9"})
        all = plays(clip, ge::classic::kRtcwPartBoth) && all;
      return answer(all);
    }
    case Move::kHeinrichRaiseDead:
    case Move::kHeinrichSpirits:
      return answer(plays("attack4", ge::classic::kRtcwPartBoth));
    case Move::kHelgaSpirit:
      sv::rtcw_anims_tell(anims, 1, ge::classic::kRtcwCondWeapons, weapon);
      sv::rtcw_anims_event(anims, ps, ge::classic::kRtcwEventFireWeapon, false, true);
      // the first of two calls spirits, the second is a gesture
      return answer((sv::rtcw_anims_clip_past(anims, ps, "attack1") & ~1) == 0);
    default:
      return Strike::kNone;
  }
}

void try_figure(const sv::RtcwCastSetup& cast, const sv::RtcwScriptBlock* block,
                const std::string& stem, lab::Lab& l, FigureTally& tally) {
  if (!sv::rtcw_anims_wear(tally.anims, 1, sv::rtcw_skin_figure(cast.skin))) return;
  ++tally.read;
  const auto knows = [&](int32_t event) -> int64_t {
    return sv::rtcw_anims_knows(tally.anims, 1, event) ? 1 : 0;
  };
  tally.pain += knows(ge::classic::kRtcwEventPain);
  tally.death += knows(ge::classic::kRtcwEventDeath);
  tally.kick += knows(ge::classic::kRtcwEventKickGrenade);
  tally.roll += knows(ge::classic::kRtcwEventRoll);
  tally.dive += knows(ge::classic::kRtcwEventDive);
  for (int32_t w = ge::classic::kRtcwWeaponMonsterAttack1;
       w <= ge::classic::kRtcwWeaponMonsterAttack3; ++w) {
    const Strike power = plays_power(tally.anims, cast.character, w);
    tally.powers += power != Strike::kNone ? 1 : 0;
    if (power == Strike::kMissing) {
      ++tally.no_power;
      l.note("figure " + tally.anims.worn[1]->name + " lacks a clip of its attack from afar");
    }
    const Strike strike = plays_strike(tally.anims, cast.character, w);
    tally.strikes += strike != Strike::kNone ? 1 : 0;
    if (strike != Strike::kMissing) continue;
    ++tally.no_strike;
    l.note("figure " + tally.anims.worn[1]->name + " drew no swing for its close attack");
  }
  if (block == nullptr) return;
  for (const sv::RtcwScriptEvent& ev : block->events) {
    for (const sv::RtcwScriptAction& a : ev.actions) {
      if (static_cast<sv::RtcwCastAction>(a.op) != sv::RtcwCastAction::kPlayAnim || a.words.empty())
        continue;
      ++tally.clips;
      ge::classic::RtcwPlayerState ps;
      ps.client = 1;
      int32_t ms = 0;
      if (sv::rtcw_anims_clip(tally.anims, ps, a.words[0], ge::classic::kRtcwPartBoth, ms))
        continue;
      ++tally.no_clip;
      l.note("maps/" + stem + ".ai:" + std::to_string(a.line) + ": playanim " + a.words[0] +
             ": figure " + tally.anims.worn[1]->name + " has no such clip");
    }
  }
}

struct GotoTally {
  int64_t gotos = 0, no_marker = 0, routed = 0, no_map = 0, to_cast = 0, no_cast = 0;
  int64_t arms = 0, no_arms = 0;  // orders that name a weapon, and those no item answers
};

// Whether the level has a character of exactly that name (`player` the player).
bool has_character(const sv::RtcwSpLevel& level, const std::string& name) {
  if (name == "player") return true;
  return std::any_of(level.entities.begin(), level.entities.end(), [&](const sv::RtcwSpEntity& c) {
    return ge::classic::rtcw_cast_for_class(c.class_name) !=
               ge::classic::RtcwCastCharacter::kNone &&
           c.ai_name == name;
  });
}

// Every marker goto of one character's block tried once from where it spawns; its gotos to other
// characters (and follows) checked for a character of that name.
void try_gotos(const sv::RtcwSpLevel& level, const sv::RtcwSpEntity& e,
               const sv::RtcwScriptBlock& block, const sv::RtcwCastSetup& cast, BotWorlds& worlds,
               const Files& files, const std::string& stem, lab::Lab& l, GotoTally& tally) {
  using CA = sv::RtcwCastAction;
  for (const sv::RtcwScriptEvent& ev : block.events) {
    for (const sv::RtcwScriptAction& a : ev.actions) {
      const auto op = static_cast<CA>(a.op);
      if (op == CA::kGotoCast || op == CA::kWalkToCast || op == CA::kCrouchToCast ||
          op == CA::kFollowCast) {
        ++tally.to_cast;
        const std::string name = op == CA::kFollowCast || a.words.empty() ? a.text : a.words[0];
        if (!has_character(level, name)) ++tally.no_cast;
        continue;
      }
      const bool names_first = op == CA::kSetAmmo || op == CA::kSetClip;
      if (names_first || op == CA::kGiveWeapon || op == CA::kTakeWeapon ||
          op == CA::kSelectWeapon) {
        ++tally.arms;
        const std::string name = names_first && !a.words.empty() ? a.words[0] : a.text;
        const bool all = op == CA::kTakeWeapon && lower(name) == "all";
        if (!all && ge::classic::rtcw_sp_find_item_by_name(name) == 0) {
          ++tally.no_arms;
          l.note("maps/" + stem + ".ai:" + std::to_string(a.line) + ": " + a.name + " " + a.text +
                 ": no item has that name");
        }
        continue;
      }
      if ((op != CA::kGotoMarker && op != CA::kWalkToMarker && op != CA::kCrouchToMarker) ||
          a.words.empty())
        continue;
      ++tally.gotos;
      const auto marker = std::find_if(
          level.entities.begin(), level.entities.end(), [&](const sv::RtcwSpEntity& m) {
            return m.spawn == sv::kRtcwSpawnAiMarker && lower(m.target_name) == lower(a.words[0]);
          });
      if (marker == level.entities.end()) {
        ++tally.no_marker;
        continue;
      }
      const size_t i = ge::classic::rtcw_cast_row(cast.character).large ? 1 : 0;
      ge::gen3::BotLib* lib = world(worlds, files, stem, i, l);
      if (lib == nullptr) {
        ++tally.no_map;
        continue;
      }
      sv::RtcwCastThink think;
      sv::RtcwCastMove move;
      sv::RtcwMoveBody body;
      body.slot = 1;
      body.origin = {e.origin[0], e.origin[1], e.origin[2] + kSeatRise};
      body.think_s = 0.05f;
      body.running_speed =
          cast.attributes[static_cast<size_t>(ge::classic::RtcwCastAttribute::kRunningSpeed)];
      body.on_ground = true;
      sv::RtcwMoveGoal goal;
      goal.at = {marker->origin[0], marker->origin[1], marker->origin[2]};
      goal.entity = marker->number;
      goal.marker = true;
      goal.area = sv::rtcw_cast_goal_area(*worlds.aas[i], nullptr, 0, goal.at);
      if (!sv::rtcw_cast_move_to(*lib, think, move, body, goal).failure) ++tally.routed;
    }
  }
}

void spawn_maps(lab::Lab& l, Files& files) {
  lab::LabTable table{
      "Each map's entities spawned for the campaign",
      {"map", "blocks", "spawned", "items", "scripted", "with a block", "left out", "gone",
       "no class", "commands", "cannot run", "casts", "with an ai block", "secrets", "treasure"},
      {}};
  std::map<std::string, int> missing;     // class without a spawn -> blocks
  std::map<std::string, int> characters;  // character -> casts set up
  int64_t spawned = 0, no_class = 0, maps = 0, all_commands = 0, all_refused = 0;
  int64_t all_casts = 0, all_with_ai = 0, all_secrets = 0, all_treasure = 0;
  GotoTally all_gotos;
  SeenTally all_seen;
  FearTally fears;
  DeathTally deaths;
  GrenadeTally grenades;
  shooters_edge::labs::RtcwAlertTally alerts;
  shooters_edge::labs::RtcwCompanyTally company;
  shooters_edge::labs::RtcwGunTally guns;
  shooters_edge::labs::RtcwSceneTally scenes;
  FigureTally figures;
  figures.anims.files = {&files, &read_figure};
  ge::core::Rng dice = ge::core::make_rng(1);
  lab::LabTable goto_table{
      "Each map's gotos: markers tried once over its bot maps, characters looked up",
      {"map", "gotos", "no marker", "no bot map", "a first move", "to a character",
       "no such character"},
      {}};
  for (const auto& [path, text] : files) {
    if (!ends_with(path, ".ents")) continue;
    const std::string stem = path.substr(5, path.size() - 5 - 5);
    std::vector<ge::brush::Entity> ents;
    std::string error;
    if (!ge::brush::parse_entities(text, &ents, &error)) {
      std::string note = stem;
      note += ": the entity lump does not parse: ";
      note += error;
      l.note(note);
      continue;
    }
    std::vector<sv::RtcwSpawnPairs> blocks;
    blocks.reserve(ents.size());
    for (const auto& e : ents) blocks.push_back(e.pairs);
    const sv::RtcwSpLevel level = sv::rtcw_sp_spawn_level(blocks, 2);
    if (!level.fault.empty()) l.note(stem + ": " + level.fault);
    // the script's blocks, to see which scripted entities find theirs
    std::vector<std::string> names;
    const auto script = files.find("maps/" + stem + ".script");
    const sv::RtcwScriptFile file(sv::RtcwScriptKind::kEntity,
                                  script != files.end() ? script->first : std::string(),
                                  script != files.end() ? script->second : std::string());
    for (const std::string& n : file.names()) names.push_back(lower(n));
    const auto ai = files.find("maps/" + stem + ".ai");
    const sv::RtcwScriptFile ai_file(sv::RtcwScriptKind::kCast,
                                     ai != files.end() ? ai->first : std::string(),
                                     ai != files.end() ? ai->second : std::string());
    shooters_edge::labs::rtcw_count_alerts(level, file, ai_file, alerts);
    shooters_edge::labs::rtcw_count_company(level, ai_file, company);
    shooters_edge::labs::rtcw_count_guns(level, ai_file, guns);
    shooters_edge::labs::rtcw_count_scenes(stem, level, file, ai_file, figures.anims.files, scenes);
    int items = 0, scripted = 0, found = 0, commands = 0, refused = 0, casts = 0, with_ai = 0;
    int32_t secrets = 0;
    BotWorlds worlds;
    GotoTally gotos;
    SeenTally seen;
    for (const sv::RtcwSpEntity& e : level.entities) {
      items += e.item != 0;
      if (ge::classic::rtcw_cast_for_class(e.class_name) != ge::classic::RtcwCastCharacter::kNone) {
        const sv::RtcwScriptRead block = ai_file.read(e.ai_name);
        const bool has = block.fault.empty() && block.found;
        const sv::RtcwCastSetup cast = sv::rtcw_cast_setup(e, has ? &block.block : nullptr);
        ++casts;
        with_ai += has ? 1 : 0;
        secrets += has ? block.block.secrets : 0;
        ++characters[std::string(ge::classic::rtcw_cast_row(cast.character).name)];
        if (has) try_gotos(level, e, block.block, cast, worlds, files, stem, l, gotos);
        try_first_seen(level, e, cast, worlds, files, stem, l, seen);
        grenades.add(cast);
        try_figure(cast, has ? &block.block : nullptr, stem, l, figures);
        try_fears(cast, has ? &block.block : nullptr, fears);
        try_death(e, cast, has ? &block.block : nullptr, dice, deaths);
      }
      if (!e.scripted) continue;
      ++scripted;
      if (std::find(names.begin(), names.end(), lower(e.script_name)) == names.end()) continue;
      ++found;
      // every command of its block read against the spawned level
      const sv::RtcwScriptRead read = file.read(e.script_name);
      secrets += read.block.secrets;
      for (const sv::RtcwScriptEvent& ev : read.block.events) {
        for (const sv::RtcwScriptAction& a : ev.actions) {
          sv::RtcwEntityCommand command;
          std::string fault;
          ++commands;
          if (sv::rtcw_entity_command_read(a, level, command, fault)) continue;
          ++refused;
          l.note(file.path() + ":" + std::to_string(a.line) + ": " + fault);
        }
      }
    }
    all_commands += commands;
    if (worlds.lib[0] != nullptr || worlds.lib[1] != nullptr) {
      goto_table.rows.push_back({stem, std::to_string(gotos.gotos), std::to_string(gotos.no_marker),
                                 std::to_string(gotos.no_map), std::to_string(gotos.routed),
                                 std::to_string(gotos.to_cast), std::to_string(gotos.no_cast)});
      all_gotos.gotos += gotos.gotos;
      all_gotos.no_marker += gotos.no_marker;
      all_gotos.no_map += gotos.no_map;
      all_gotos.routed += gotos.routed;
      all_gotos.to_cast += gotos.to_cast;
      all_gotos.no_cast += gotos.no_cast;
      all_gotos.arms += gotos.arms;
      all_gotos.no_arms += gotos.no_arms;
      all_seen.caches += (worlds.routes[0] != nullptr) + (worlds.routes[1] != nullptr);
      all_seen.asked += seen.asked;
      all_seen.routed += seen.routed;
      all_seen.found += seen.found;
      all_seen.hides += seen.hides;
      all_seen.attacks += seen.attacks;
    }
    all_refused += refused;
    all_casts += casts;
    // the player is a cast too: its block holds most of a level's secrets
    const sv::RtcwScriptRead player = ai_file.read("player");
    secrets += player.found ? player.block.secrets : 0;
    sv::RtcwMission mission;
    sv::rtcw_mission_count(mission, level, secrets);
    all_secrets += mission.secrets;
    all_treasure += mission.treasure;
    all_with_ai += with_ai;
    for (const std::string& n : level.notes) ++missing[n];
    ++maps;
    spawned += static_cast<int64_t>(level.entities.size());
    no_class += static_cast<int64_t>(level.notes.size());
    table.rows.push_back({stem, std::to_string(blocks.size()),
                          std::to_string(level.entities.size()), std::to_string(items),
                          std::to_string(scripted), std::to_string(found),
                          std::to_string(level.dropped), std::to_string(level.gone),
                          std::to_string(level.notes.size()), std::to_string(commands),
                          std::to_string(refused), std::to_string(casts), std::to_string(with_ai),
                          std::to_string(mission.secrets), std::to_string(mission.treasure)});
  }
  if (maps == 0) return;
  l.table(table);
  for (const auto& [n, count] : missing) l.note(n + " (" + std::to_string(count) + " blocks)");
  l.metric("entities-spawned", static_cast<double>(spawned), "count");
  l.metric("entities-without-class", static_cast<double>(no_class), "count");
  l.metric("entity-commands-read", static_cast<double>(all_commands), "count");
  l.metric("entity-commands-broken", static_cast<double>(all_refused), "count");
  l.metric("casts-set-up", static_cast<double>(all_casts), "count");
  l.metric("casts-with-an-ai-block", static_cast<double>(all_with_ai), "count");
  l.metric("secrets", static_cast<double>(all_secrets), "count");
  l.metric("treasure", static_cast<double>(all_treasure), "count");
  lab::LabTable kinds{"The characters the campaign's maps set up", {"character", "casts"}, {}};
  for (const auto& [name, count] : characters) kinds.rows.push_back({name, std::to_string(count)});
  l.table(kinds);
  l.metric("wait-asleep", static_cast<double>(alerts.asleep), "count");
  l.metric("wait-asleep-woken-by-a-script", static_cast<double>(alerts.named), "count");
  l.metric("alert-orders", static_cast<double>(alerts.orders), "count");
  l.metric("alert-orders-to-characters", static_cast<double>(alerts.to_casts), "count");
  l.metric("alert-orders-to-nothing", static_cast<double>(alerts.nothing), "count");
  l.metric("characters-that-take-orders", static_cast<double>(company.takes_orders), "count");
  l.metric("orders-a-script-hears", static_cast<double>(company.answers), "count");
  l.metric("doorways", static_cast<double>(company.doorways), "count");
  l.metric("doorways-to-nothing", static_cast<double>(company.doorless), "count");
  l.metric("doorways-with-places", static_cast<double>(company.with_places), "count");
  l.metric("places-to-wait", static_cast<double>(company.places), "count");
  l.metric("mounted-guns", static_cast<double>(guns.guns), "count");
  l.metric("orders-to-a-gun", static_cast<double>(guns.orders), "count");
  l.metric("orders-to-no-gun", static_cast<double>(guns.nowhere), "count");
  l.metric("guns-a-script-keeps", static_cast<double>(guns.answers), "count");
  for (const std::string& n : scenes.notes) l.note(n);
  l.metric("scene-orders", static_cast<double>(scenes.orders), "count");
  l.metric("scene-orders-refused", static_cast<double>(scenes.refused), "count");
  l.metric("orders-to-come", static_cast<double>(scenes.to_come), "count");
  l.metric("faults-as-levels-start", static_cast<double>(scenes.faults), "count");
  l.metric("fear-a-flamethrower", static_cast<double>(fears.flames), "count");
  l.metric("fear-a-lit-grenade", static_cast<double>(fears.grenades), "count");
  l.metric("avoiddanger-events", static_cast<double>(fears.hears), "count");
  l.metric("carry-a-grenade", static_cast<double>(grenades.carry), "count");
  l.metric("kick-grenades-back", static_cast<double>(grenades.kick), "count");
  l.metric("rise-again", static_cast<double>(deaths.rises), "count");
  l.metric("drop-a-weapon", static_cast<double>(deaths.drops), "count");
  l.metric("use-targets-at-death", static_cast<double>(deaths.targets), "count");
  l.metric("pain-events", static_cast<double>(deaths.pains), "count");
  l.metric("death-events", static_cast<double>(deaths.deaths), "count");
  if (figures.read != 0) {
    for (const std::string& f : figures.anims.faults) l.note(f);
    l.metric("figures-read",
             static_cast<double>(std::ranges::count_if(figures.anims.figures,
                                                       [](const auto& f) { return f->reads; })),
             "count");
    l.metric("wear-a-figure", static_cast<double>(figures.read), "count");
    l.metric("figure-shows-pain", static_cast<double>(figures.pain), "count");
    l.metric("figure-dies", static_cast<double>(figures.death), "count");
    l.metric("figure-kicks", static_cast<double>(figures.kick), "count");
    l.metric("figure-rolls", static_cast<double>(figures.roll), "count");
    l.metric("figure-dives", static_cast<double>(figures.dive), "count");
    l.metric("close-attacks", static_cast<double>(figures.strikes), "count");
    l.metric("close-attacks-without-clip", static_cast<double>(figures.no_strike), "count");
    l.metric("far-attacks", static_cast<double>(figures.powers), "count");
    l.metric("far-attacks-without-clip", static_cast<double>(figures.no_power), "count");
    l.metric("clip-orders", static_cast<double>(figures.clips), "count");
    l.metric("clip-orders-without-clip", static_cast<double>(figures.no_clip), "count");
  }
  if (goto_table.rows.empty()) return;
  l.table(goto_table);
  l.metric("marker-gotos", static_cast<double>(all_gotos.gotos), "count");
  l.metric("marker-gotos-without-marker", static_cast<double>(all_gotos.no_marker), "count");
  l.metric("marker-gotos-moved", static_cast<double>(all_gotos.routed), "count");
  l.metric("character-gotos", static_cast<double>(all_gotos.to_cast), "count");
  l.metric("character-gotos-without-character", static_cast<double>(all_gotos.no_cast), "count");
  l.metric("weapon-orders", static_cast<double>(all_gotos.arms), "count");
  l.metric("weapon-orders-without-item", static_cast<double>(all_gotos.no_arms), "count");
  l.metric("route-caches-taken", static_cast<double>(all_seen.caches), "count");
  l.metric("first-seen-asked", static_cast<double>(all_seen.asked), "count");
  l.metric("first-seen-routed", static_cast<double>(all_seen.routed), "count");
  l.metric("first-seen-found", static_cast<double>(all_seen.found), "count");
  l.metric("hiding-places-found", static_cast<double>(all_seen.hides), "count");
  l.metric("attack-spots-found", static_cast<double>(all_seen.attacks), "count");
}

void run(lab::Lab& l) {
  Files files;
  const std::string content = l.arg("content");
  if (content.empty()) {
    fixture(files);
  } else if (!load(l, content, files)) {
    return;
  }
  // The maps: every stem with a script file of either kind.
  std::map<std::string, std::pair<const std::string*, const std::string*>> maps;
  for (const auto& [path, text] : files) {
    if (path.rfind("maps/", 0) != 0 || ends_with(path, ".ents") || ends_with(path, ".aas") ||
        ends_with(path, ".rcd"))
      continue;
    const bool ai = ends_with(path, ".ai");
    const std::string stem = path.substr(5, path.size() - 5 - (ai ? 3 : 7));
    (ai ? maps[stem].second : maps[stem].first) = &text;
  }
  lab::LabTable table{
      "Each map's level scripts",
      {"map", "entity blocks", "cast blocks", "events", "actions", "faults", "spawn actions run"},
      {}};
  std::map<std::string, int> uses;  // action name (kind-tagged) -> uses in the files
  int64_t blocks = 0, events = 0, actions = 0, fault_count = 0, run_total = 0;
  for (const auto& [stem, pair] : maps) {
    Level level;
    std::vector<std::string> faults;
    int counts[2] = {0, 0};
    int64_t map_events = 0, map_actions = 0;
    for (int k = 0; k < 2; ++k) {
      const std::string* text = k == 0 ? pair.first : pair.second;
      if (!text) continue;
      const auto kind = k == 0 ? sv::RtcwScriptKind::kEntity : sv::RtcwScriptKind::kCast;
      const sv::RtcwScriptFile f(kind, "maps/" + stem + (k == 0 ? ".script" : ".ai"), *text);
      for (const std::string& fault : f.faults()) faults.push_back(fault);
      for (const std::string& name : f.names()) {
        const sv::RtcwScriptRead r = f.read(name);
        ++counts[k];
        sv::RtcwScript s;
        s.kind = kind;
        s.name = name;
        s.player = kind == sv::RtcwScriptKind::kCast && lower(name) == "player";
        s.events = r.block.events;
        s.shape = r.block.kit;
        for (const auto& e : s.events) {
          ++map_events;
          for (const auto& a : e.actions) {
            ++map_actions;
            ++uses[std::string(k == 0 ? "entity " : "cast ") +
                   std::string(sv::rtcw_script_action_name(kind, a.op))];
          }
        }
        level.scripts.push_back(std::move(s));
      }
    }
    for (int pass = 0; pass < 2; ++pass) {
      const auto kind = pass == 0 ? sv::RtcwScriptKind::kCast : sv::RtcwScriptKind::kEntity;
      for (size_t i = 0; i < level.scripts.size(); ++i) {
        if (level.scripts[i].kind == kind) level.by_name[lower(level.scripts[i].name)].push_back(i);
      }
    }
    WalkHost host{level, faults};
    for (sv::RtcwScript& s : level.scripts) {
      sv::rtcw_script_event(s, static_cast<uint8_t>(sv::RtcwEntityEvent::kSpawn), "", 0, host);
    }
    for (const std::string& f : faults) l.note(f);
    blocks += counts[0] + counts[1];
    events += map_events;
    actions += map_actions;
    fault_count += static_cast<int64_t>(faults.size());
    run_total += level.steps;
    table.rows.push_back(
        {stem, std::to_string(counts[0]), std::to_string(counts[1]), std::to_string(map_events),
         std::to_string(map_actions), std::to_string(faults.size()),
         std::to_string(level.steps) + (level.steps >= kStepsMost ? " (cut)" : "")});
  }
  l.table(table);
  std::vector<std::pair<std::string, int>> ranked(uses.begin(), uses.end());
  std::stable_sort(ranked.begin(), ranked.end(),
                   [](const auto& a, const auto& b) { return a.second > b.second; });
  lab::LabTable most{"Actions across the campaign, most used first", {"action", "uses"}, {}};
  for (const auto& [name, n] : ranked) most.rows.push_back({name, std::to_string(n)});
  l.table(most);
  spawn_maps(l, files);
  l.metric("maps", static_cast<double>(maps.size()), "count");
  l.metric("blocks", static_cast<double>(blocks), "count");
  l.metric("events", static_cast<double>(events), "count");
  l.metric("actions", static_cast<double>(actions), "count");
  l.metric("spawn-actions-run", static_cast<double>(run_total), "count");
  l.metric("faults", static_cast<double>(fault_count), "count");
  if (fault_count > 0) {
    l.fail(
        "se-rtcw-campaign: " + std::to_string(fault_count) + " script faults (the notes name each)",
        "next: a fault in the game's own files is a reader bug: compare the reader with the file "
        "at that line");
  }
}

const lab::LabSpec kSpec{
    "se-rtcw-campaign",
    lab::LabKind::scenario,
    "game:shooters_edge",
    "games/shooters_edge/rtcw/server (rtcw_script, rtcw_script_run): Return to Castle "
    "Wolfenstein's "
    "level scripts read and their spawn events run",
    "shooter",
    "Does every level script of Return to Castle Wolfenstein's campaign read under our rules, and "
    "how far do "
    "its spawn events run?",
    {
        {"content", "", "a .pk3 or a directory of them (none: the fixture)"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
