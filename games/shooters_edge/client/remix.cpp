// Classic remix's settings, its check and the map's items swapped (remix.hpp).
//
// ge:summary Classic remix: the cr_ settings, the two-full-games check, the entity text rewrite
// ge:keywords remix cr_enabled cr_items remix_check remix_entities entity-text spawnflags
// ge:skill shooter classicenhance
// ge:test tests/shooters_edge_remix_test.cpp
#include "shooters_edge/client/remix.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <system_error>

#include "brush/cells.hpp"
#include "brush/read.hpp"
#include "progs/entity_text.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/game_folder.hpp"
#include "shooters_edge/client/held.hpp"
#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/client/load_order.hpp"
#include "shooters_edge/profiles/remix.hpp"
#include "shooters_edge/profiles/remix_monsters.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::client {

namespace {

namespace pf = shooters_edge::profiles;

// The value of `key` in a block ("" when it has none).
std::string_view value_of(const ge::progs::EntityBlock& b, std::string_view key) {
  for (const auto& [k, v] : b.pairs)
    if (k == key) return v;
  return {};
}

void count(RemixReport& r, std::string_view from, std::string_view to) {
  for (RemixSwap& s : r.swaps)
    if (s.from == from && s.to == to) {
      s.count++;
      return;
    }
  r.swaps.push_back({std::string(from), std::string(to), 1});
}

std::string lower_ascii(std::string_view s) {
  std::string out(s);
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return out;
}

// The folder of the install at `basedir` named `name` in any case, as it is spelled on disk, or "".
std::string pack_folder(const std::string& basedir, std::string_view name) {
  std::error_code ec;
  for (const std::filesystem::directory_entry& e : std::filesystem::directory_iterator(basedir, ec))
    if (e.is_directory(ec) && lower_ascii(e.path().filename().string()) == name)
      return e.path().filename().string();
  return {};
}

void write_block(const ge::progs::EntityBlock& b, std::string& out) {
  out += "{\n";
  for (const auto& [k, v] : b.pairs) {
    out += '"';
    out += k;
    out += "\" \"";
    out += v;
    out += "\"\n";
  }
  out += "}\n";
}

}  // namespace

// What a cr_ switch naming a game takes: a game's id, as fs_basegame and SELECT GAME know it.
constexpr std::string_view kWhoseValues =
    "\"\": the played game's own (the default); q1: Quake's; q2: Quake II's";

// cr_physics names a game by its body alone, so a game with no content loaded may be named too.
constexpr std::string_view kPhysicsValues =
    "\"\": the played game's own (the default); q1: Quake's; q2: Quake II's; q3: Quake III Arena's";

// The announcer and the awards are Quake III Arena's alone: the other games have neither.
constexpr std::string_view kVoiceValues =
    "\"\": the played game's own (the default: none in Quake or Quake II); q3: Quake III "
    "Arena's";

void bind_remix(ge::console::Cvars& cvars, RemixSettings* out) {
  // The server's settings (M18u13c): the window's own match plays them and tells them to everyone
  // who joins (`remix_info_lines`); kept in the player's config for the next match hosted.
  constexpr uint32_t kServerSetting =
      ge::console::kServer | ge::console::kServerInfo | ge::console::kArchive;
  cvars.bind({.name = "cr_enabled",
              .fallback = "0",
              .flags = kServerSetting,
              .help = "Whether classic remix is on: one classic game played with another's maps "
                      "and items, which needs two classic games loaded as full games.",
              .kind = ge::console::CvarKind::boolean,
              .values = "0: each game plays with its own maps and items alone (the default); 1: "
                        "the other full game's maps load too, and cr_items may swap the items"},
             &out->enabled);
  cvars.bind({.name = "cr_items",
              .fallback = "",
              .flags = kServerSetting,
              .help = "Whose items a map is played with under classic remix; the HUD follows "
                      "them.",
              .kind = ge::console::CvarKind::text,
              .values = kWhoseValues,
              .related = "cr_monsters cr_models cr_sounds"},
             &out->items);
  cvars.bind({.name = "cr_models",
              .fallback = "",
              .flags = kServerSetting,
              .help = "Whose figure the players are drawn as under classic remix, from the next "
                      "map.",
              .kind = ge::console::CvarKind::text,
              .values = kWhoseValues,
              .related = "cr_items cr_sounds"},
             &out->models);
  cvars.bind({.name = "cr_physics",
              .fallback = "",
              .flags = kServerSetting,
              .help = "Whose movement the players run, jump and strafe with under classic remix, "
                      "and whose collision carries them along walls, up steps and onto the "
                      "ground, from the next map.",
              .kind = ge::console::CvarKind::text,
              .values = kPhysicsValues,
              .related = "cr_items"},
             &out->physics);
  cvars.bind({.name = "cr_sounds",
              .fallback = "",
              .flags = kServerSetting,
              .help = "Whose sounds a match is heard with under classic remix: the shots, blasts, "
                      "pickups and the players' jumps, pain and deaths, the items keeping the "
                      "played game's sounds unless this names another game.",
              .kind = ge::console::CvarKind::text,
              .values = kWhoseValues,
              .related = "cr_items cr_models"},
             &out->sounds);
  cvars.bind({.name = "cr_announcer",
              .fallback = "",
              .flags = kServerSetting,
              .help = "Whose announcer speaks under classic remix: Quake III Arena's voice "
                      "counting the match down, telling the lead taken, tied or lost, the time and "
                      "the frags left, and the awards while cr_awards gives them.",
              .kind = ge::console::CvarKind::text,
              .values = kVoiceValues,
              .related = "cr_awards cr_sounds"},
             &out->announcer);
  cvars.bind({.name = "cr_awards",
              .fallback = "",
              .flags = kServerSetting,
              .help = "Whose awards a match gives under classic remix: Quake III Arena's medals "
                      "for two kills close together, two precise hits in a row and a kill in "
                      "close combat, said by the announcer while cr_announcer names it.",
              .kind = ge::console::CvarKind::text,
              .values = kVoiceValues,
              .related = "cr_announcer"},
             &out->awards);
  cvars.bind({.name = "cr_bots",
              .fallback = "",
              .flags = kServerSetting,
              .help = "Whose bots play a match under classic remix: Quake III Arena's own bots, "
                      "each with its character, skill and chat, join as guests, wearing this "
                      "match's bodies and weapons and picking up its items, from the next map.",
              .kind = ge::console::CvarKind::text,
              .values = "\"\": the played game's own bots (the default); q3: Quake III Arena's",
              .related = "cr_items cr_physics sv_bots"},
             &out->bots);
  cvars.bind({.name = "cr_over_mods",
              .fallback = "0",
              .flags = kServerSetting,
              .help = "Whether classic remix's choices hold over a mod's own rules too, so "
                      "cr_physics moves the players as it names even while a mod plays (a mod's "
                      "weapons stay its own).",
              .kind = ge::console::CvarKind::boolean,
              .values = "0: a mod keeps its own physics (the default); 1: cr_physics is set over "
                        "the mod's"},
             &out->over_mods);
  cvars.bind({.name = "cr_monsters",
              .fallback = "",
              .flags = kServerSetting,
              .help = "Whose monsters a map is played with under classic remix, each with its own "
                      "health, attacks and sounds, from the next map.",
              .kind = ge::console::CvarKind::text,
              .values = kWhoseValues,
              .related = "cr_items cr_expansions"},
             &out->monsters);
  cvars.bind({.name = "cr_menu",
              .fallback = "",
              .flags = ge::console::kArchive,
              .help = "Whose menu is drawn under classic remix: its pictures, titles and cursor, "
                      "the console's background, and the letters the menu, the console and the "
                      "status bar's counts are written in. The pages and their settings stay the "
                      "played game's.",
              .kind = ge::console::CvarKind::text,
              .values = kWhoseValues,
              .related = "cr_items cr_sounds"},
             &out->menu);
  cvars.bind({.name = "cr_expansions",
              .fallback = "1",
              .flags = kServerSetting,
              .help = "Whether classic remix takes the mission packs in too: the other game's "
                      "packs' maps, their weapons and items swapped by what they do, and the "
                      "played pack's own weapons laid down where it has them.",
              .kind = ge::console::CvarKind::boolean,
              .values = "0: the base games alone, a pack's own items left out; 1: the packs "
                        "installed beside each game too (the default)",
              .related = "cr_items cr_monsters"},
             &out->expansions);
  cvars.bind({.name = "cr_items_strong_min",
              .fallback = "1",
              .flags = kServerSetting,
              .help = "How many strong weapons (the rocket launcher's kind) a remixed map keeps at "
                      "least, when it has two weapons or more.",
              .kind = ge::console::CvarKind::integer,
              .min = 0,
              .max = 8,
              .values = "0: as the item table gives them; 1: one at least (the default); N: that "
                        "many at least"},
             &out->balance.strong_min);
  cvars.bind({.name = "cr_items_strong_share",
              .fallback = "0.4",
              .flags = kServerSetting,
              .help = "The share of a remixed map's weapons that may be strong at most; the "
                      "rest are lowered.",
              .kind = ge::console::CvarKind::number,
              .min = 0,
              .max = 1,
              .values = "0: none strong; 0.4: two strong of five weapons (the default); 1: no "
                        "limit"},
             &out->balance.strong_share);
  cvars.bind({.name = "cr_items_strong_same",
              .fallback = "2",
              .flags = kServerSetting,
              .help = "How many copies of one strong weapon a remixed map keeps at most; the rest "
                      "are lowered, the one nearest a strong armour first.",
              .kind = ge::console::CvarKind::integer,
              .min = 0,
              .max = 8,
              .values = "0: no limit; 2: two of a kind at most (the default)"},
             &out->balance.strong_same);
  cvars.bind({.name = "cr_items_weak_same",
              .fallback = "2",
              .flags = kServerSetting,
              .help = "How many copies of one weak weapon (the shotguns' kind) a remixed map keeps "
                      "at most; the rest become boxes of its ammunition.",
              .kind = ge::console::CvarKind::integer,
              .min = 0,
              .max = 16,
              .values = "0: no limit; N: at most that many (2 the default)"},
             &out->balance.weak_same);
  cvars.bind({.name = "cr_items_pool_radius",
              .fallback = "160",
              .flags = kServerSetting,
              .help = "How near one another a map's small pickups lie to be gathered into the "
                      "other game's larger ones.",
              .kind = ge::console::CvarKind::number,
              .min = 0,
              .max = 1024,
              .values = "0: gathers none, each laid down alone; 160: within 160 units (the "
                        "default); N: within that many units"},
             &out->balance.pool_radius);
}

std::vector<KnownGame> known_games(const BaseGame& base, std::string_view played,
                                   const std::string& played_basedir) {
  std::vector<KnownGame> out;
  for (const ge::classic::content::Profile& p : ge::classic::content::kProfiles) {
    KnownGame g;
    g.id = std::string(p.id);
    g.basedir = p.id == played ? played_basedir : base.dir(p.id);
    std::string found, why;
    if (g.basedir.empty() || !remixes(p) || !check_game_folder(g.basedir, &found, &why, p))
      continue;
    g.basedir = found;
    g.edition = edition_of(found, p);
    out.push_back(std::move(g));
  }
  return out;
}

RemixState remix_check(const RemixSettings& s, std::string_view played,
                       std::span<const KnownGame> games) {
  RemixState st;
  if (!s.enabled) return st;
  bool played_full = false;
  const KnownGame* other = nullptr;
  for (const KnownGame& g : games) {
    if (g.id == played) {
      played_full = played_full || g.edition == Edition::full;
    } else if (g.edition == Edition::full && other == nullptr) {
      other = &g;
    }
  }
  const ge::classic::content::Profile* mine = ge::classic::content::find_profile(played);
  const std::string name = mine != nullptr ? std::string(mine->what) : std::string(played);
  if (!played_full) {
    st.why = "Classic remix needs the full game: " + name + " is loaded from its " +
             "shareware or demo files. Load its full game in SELECT GAME.";
    return st;
  }
  if (other == nullptr) {
    st.why =
        "Classic remix needs a second classic game loaded as a full game. Load one in SELECT "
        "GAME.";
    return st;
  }
  st.on = true;
  st.other = other->id;
  st.other_basedir = other->basedir;
  st.expansions = s.expansions;
  return st;
}

std::string_view items_game(const RemixSettings& s, std::string_view played) {
  for (const ge::classic::content::Profile& p : ge::classic::content::kProfiles)
    if (p.id == s.items) return p.id;
  return played;  // "" or an id no game has: the played game's own
}

const profiles::RemixArsenal* worn_arsenal(const RemixSettings& s, const RemixState& state,
                                           std::string_view played) {
  if (!state.on) return nullptr;
  return profiles::remix_arsenal(played, items_game(s, played));
}

const profiles::RemixLooks* worn_looks(const RemixSettings& s, const RemixState& state,
                                       std::string_view played) {
  if (!state.on) return nullptr;
  return profiles::remix_looks(played, items_game(s, played));
}

const profiles::RemixFigure* worn_figure(const RemixSettings& s, const RemixState& state,
                                         std::string_view played) {
  if (!state.on) return nullptr;
  RemixSettings of_models = s;
  of_models.items = s.models;
  return profiles::remix_figure(played, items_game(of_models, played));
}

const profiles::RemixPhysics* worn_physics(const RemixSettings& s, const RemixState& state,
                                           std::string_view played) {
  if (!state.on) return nullptr;
  // A body needs none of its game's content, so the table answers for every game it has a row for.
  return profiles::remix_physics(played, s.physics);
}

std::string_view heard_game(const RemixSettings& s, const RemixState& state,
                            std::string_view played) {
  if (!state.on) return {};
  RemixSettings of_sounds = s;
  of_sounds.items = s.sounds;
  return items_game(of_sounds, played);
}

std::string_view voice_game(std::string_view asked, const RemixState& state,
                            std::string_view played) {
  constexpr std::string_view kVoice = "q3";  // the one game with an announcer and awards
  return state.on && asked == kVoice && played != kVoice ? kVoice : std::string_view();
}

bool rules_keep_own(const GameContent& content, const RemixFiles& r, const ListenOptions& next) {
  if (!content.module.empty() || !content.native_library.empty()) return true;
  if (next.pack_rules && !content.pack_module.empty()) return true;       // a pack's own rules
  const bool campaign = !listen_rules_set(next) || wants_campaign(next);  // start_map's rule
  return campaign && content.campaign != nullptr && !r.pack.empty();
}

bool remix_dress(RemixFiles& r, const RemixSettings& s, std::string_view played) {
  const profiles::RemixArsenal* worn = r.mod_rules ? nullptr : worn_arsenal(s, r.state, played);
  const profiles::RemixLooks* looks = r.mod_rules ? nullptr : worn_looks(s, r.state, played);
  const profiles::RemixArms* arms =
      r.mod_rules || !r.state.on ? nullptr : profiles::remix_arms(played, items_game(s, played));
  const profiles::RemixFigure* figure = worn_figure(s, r.state, played);
  const profiles::RemixPhysics* physics =
      r.mod_rules && !s.over_mods ? nullptr : worn_physics(s, r.state, played);
  const std::string_view heard = heard_game(s, r.state, played);
  RemixSettings of_monsters = s;
  of_monsters.sounds = s.monsters;
  const std::string_view monsters = heard_game(of_monsters, r.state, played);
  RemixSettings of_menu = s;
  of_menu.sounds = s.menu;
  const std::string_view menu = heard_game(of_menu, r.state, played);
  const std::string_view charset = menu;  // the menu's game writes its letters too
  const std::string_view voice = voice_game(s.announcer, r.state, played);
  const std::string_view awards = voice_game(s.awards, r.state, played);
  const std::string_view bots = voice_game(s.bots, r.state, played);
  if (worn == r.worn && looks == r.looks && arms == r.arms && figure == r.figure &&
      physics == r.physics && heard == r.heard && monsters == r.monsters && menu == r.menu &&
      charset == r.charset && voice == r.voice && awards == r.awards && bots == r.bots)
    return false;
  r.bots = bots;
  r.voice = voice;
  r.awards = awards;
  r.heard = heard;
  r.monsters = monsters;
  r.menu = menu;
  r.charset = charset;
  if (r.played.empty()) r.played = std::string(played);
  r.worn = worn;
  r.looks = looks;
  r.arms = arms;
  r.figure = figure;
  r.physics = physics;
  return true;
}

std::vector<std::string> worn_lines(const RemixFiles& r, const std::vector<std::string>& own) {
  std::vector<std::string> lines =
      r.worn != nullptr ? profiles::arsenal_lines(r.worn->arsenal) : own;
  if (r.looks != nullptr) lines.push_back("set sv_wear \"" + std::string(r.looks->items) + "\"");
  if (r.arms != nullptr) lines.push_back("set sv_wear \"" + std::string(r.arms->items) + "\"");
  if (r.physics != nullptr)
    for (const std::string_view line : r.physics->lines) lines.emplace_back(line);
  // Quake II's sounds on rules of another game: its footsteps too, at each stride of a run.
  if (r.heard == "q2" && r.played != "q2") lines.emplace_back("set g_footsteps 1");
  return lines;
}

std::vector<std::string> remix_info_lines(const RemixFiles& r) {
  std::vector<std::string> out;
  if (!r.state.on) return out;
  out.emplace_back("serverinfo cr_enabled 1");
  const auto tell = [&](std::string_view key, std::string_view game) {
    if (!game.empty() && game != r.played)
      out.push_back("serverinfo " + std::string(key) + " " + std::string(game));
  };
  tell("cr_items", r.worn != nullptr    ? r.worn->items
                   : r.looks != nullptr ? r.looks->items
                   : r.arms != nullptr  ? r.arms->items
                                        : std::string_view());
  tell("cr_models", r.figure != nullptr ? r.figure->models : std::string_view());
  tell("cr_physics", r.physics != nullptr ? r.physics->physics : std::string_view());
  tell("cr_sounds", r.heard);
  tell("cr_monsters", r.monsters);
  tell("cr_announcer", r.voice);
  tell("cr_awards", r.awards);
  tell("cr_bots", r.bots);
  return out;
}

RemixSettings remix_told(std::span<const std::pair<std::string, std::string>> info) {
  RemixSettings s;
  for (const auto& [k, v] : info) {
    if (k == "cr_enabled") s.enabled = v == "1";
    if (k == "cr_items") s.items = v;
    if (k == "cr_models") s.models = v;
    if (k == "cr_physics") s.physics = v;
    if (k == "cr_sounds") s.sounds = v;
    if (k == "cr_monsters") s.monsters = v;
    if (k == "cr_announcer") s.announcer = v;
    if (k == "cr_awards") s.awards = v;
    if (k == "cr_bots") s.bots = v;
  }
  return s;
}

void tell_remix(ListenOptions& opt, const RemixFiles& r, const BaseGame& base,
                std::string_view played, const std::string& basedir) {
  opt.remix_info = remix_info_lines(r);
  opt.guest_bots = std::string(r.bots);
  opt.guest_bots_dir.clear();
  if (r.bots.empty()) return;
  for (const KnownGame& g : known_games(base, played, basedir))
    if (g.id == r.bots) opt.guest_bots_dir = g.basedir;
}

void wear_lines(ListenOptions& opt, const RemixFiles& r, const std::vector<std::string>& own) {
  opt.arsenal = worn_lines(r, own);
  opt.remix_info = remix_info_lines(r);
  opt.over_mod.clear();
  if (r.mod_rules && r.physics != nullptr)
    for (const std::string_view line : r.physics->lines) opt.over_mod.emplace_back(line);
}

std::string remix_off_line(const std::string& why) {
  return !why.empty()
             ? why
             : "Classic remix is off, so the cr_ settings change nothing: set cr_enabled 1 "
               "first, then start the map again.";
}

std::string worn_line(const RemixFiles& r) {
  const std::string_view items = r.worn != nullptr    ? r.worn->items
                                 : r.looks != nullptr ? r.looks->items
                                 : r.arms != nullptr  ? r.arms->items
                                                      : std::string_view();
  const auto whose = [](std::string_view id) {
    const ge::classic::content::Profile* other = ge::classic::content::find_profile(id);
    const std::string_view named = other != nullptr ? other->what : profiles::physics_game(id);
    return std::string(named.empty() ? id : named) + "'s";
  };
  std::string line = items.empty() ? "From the next map the weapons and armour are the game's own"
                                   : "From the next map the weapons and armour are " + whose(items);
  line += r.figure == nullptr ? "; the players are the game's own"
                              : "; the players are " + whose(r.figure->models);
  line += r.physics == nullptr ? " and move as its own."
                               : " and move as " + whose(r.physics->physics) + ".";
  if (!r.heard.empty() && r.heard != r.played) line += " The sounds are " + whose(r.heard) + ".";
  if (!r.monsters.empty() && r.monsters != r.played)
    line += " The monsters are " + whose(r.monsters) + ".";
  return line;
}

std::string worn_news(const RemixFiles& r, std::string& said) {
  std::string line = worn_line(r);
  if (line == (said.empty() ? worn_line(RemixFiles{}) : said)) return "";
  said = line;
  return line;
}

bool load_worn_held(const GameAdapter& game, const RemixFiles& remix, const SearchPath& own,
                    std::span<const std::string> dirs, std::vector<ge::viewmodel::HeldModel>& out) {
  // A game library of Quake II's in the game's folder plays the match: Quake II's held set by
  // Quake II's names, read from the mod's folder over Quake II's packs (its own guns first).
  std::filesystem::path lib;
  if (const server::GameModule* m =
          remix.files.vfs.sources.empty() ? nullptr : server::folder_library(own.folder, lib))
    return load_held_set(adapter_of(m->id), remix.files, dirs, out);
  if (remix.worn == nullptr && remix.looks == nullptr) return load_held_set(game, own, dirs, out);
  profiles::GameProfile dressed = *game.game;
  dressed.pack_held_weapons = {};  // the worn game's weapons only: no mission pack's after them
  // The renamed rules' own view models, in their weapon order, by the names the players are told.
  std::vector<std::string_view> renamed;
  if (remix.worn != nullptr) {
    dressed.held_weapons = remix.worn->held;
  } else {
    std::vector<std::string_view> played;  // the played rules' view models, in weapon order
    if (const ClientModule* m = client_module(remix.looks->played);
        m != nullptr && m->held_view_models != nullptr)
      m->held_view_models(played);
    for (const std::string_view model : played) {
      const profiles::Look* l = profiles::look_of(remix.looks->looks, model);
      renamed.push_back(l != nullptr ? l->to : model);
    }
    dressed.held_weapons = renamed;
  }
  GameAdapter wearing = game;
  wearing.game = &dressed;
  return load_held_set(wearing, remix.files, dirs, out);
}

namespace {

// One item of the map as the remix carries it.
struct Item {
  size_t block = 0;
  std::string cls;  // the map's class name
  int32_t flags = 0;
  float at[3] = {0, 0, 0};
  std::string becomes;  // "" dropped
  int32_t bits = 0;
  const pf::PoolItem* pool = nullptr;
  // More of a pool laid on this spot, past the one `becomes` names: (class, variant bits).
  std::vector<std::pair<std::string, int32_t>> also;
  const pf::PackSpawn* pack = nullptr;  // the played pack's own weapon for its role, if any
  std::string by_role;                  // what the role table gave, before the balance
};

std::string where(const Item& it) {
  char b[64];
  std::snprintf(b, sizeof b, "(%.0f %.0f %.0f)", static_cast<double>(it.at[0]),
                static_cast<double>(it.at[1]), static_cast<double>(it.at[2]));
  return b;
}

// The weapons of the map balanced in `to`'s tiers (profiles/remix.hpp).
void balance_weapons(std::vector<Item>& items, std::string_view to, const pf::RemixBalance& bal,
                     RemixReport& r) {
  std::vector<size_t> weapons;
  for (size_t i = 0; i < items.size(); i++)
    if (!items[i].becomes.empty() && pf::weapon_tier(to, items[i].becomes) > 0)
      weapons.push_back(i);
  const auto tier = [&](size_t i) { return pf::weapon_tier(to, items[i].becomes); };
  const auto strong_count = [&] {
    int n = 0;
    for (size_t i : weapons) n += tier(i) >= pf::kStrongTier ? 1 : 0;
    return n;
  };
  r.weapons = static_cast<int>(weapons.size());
  r.strong_by_role = strong_count();
  const int n = static_cast<int>(weapons.size());
  const int floor = n >= 2 ? std::min(bal.strong_min, n) : 0;
  const int cap = std::max(floor, static_cast<int>(std::ceil(bal.strong_share * float(n))));
  // Lowered: to the target's best weak weapon the map has fewest of (the first in the table on a
  // tie), the strong copy nearest a strong pickup first (`kStrongPickups`), else the last in it.
  int weak_tier = 0;
  for (const pf::WeaponTier& w : pf::kWeaponTiers)
    if (w.game == to && w.tier < pf::kStrongTier) weak_tier = std::max(weak_tier, w.tier);
  const auto weak_pick = [&] {
    std::string_view pick;
    int fewest = 1 << 30;
    for (const pf::WeaponTier& w : pf::kWeaponTiers) {
      if (w.game != to || w.tier != weak_tier) continue;
      int there = 0;
      for (size_t i : weapons) there += items[i].becomes == w.class_name ? 1 : 0;
      if (there < fewest) {
        fewest = there;
        pick = w.class_name;
      }
    }
    return pick;
  };
  const auto near_strong = [&](size_t i) {  // squared distance to the nearest strong pickup
    float best = -1;
    for (const Item& p : items) {
      bool strong = false;
      for (const pf::StrongPickup& s : pf::kStrongPickups)
        strong = strong || (s.game == to && p.becomes == s.class_name &&
                            (s.bits < 0 || (p.bits & pf::kItemBits) == s.bits));
      if (!strong) continue;
      float d2 = 0;
      for (int a = 0; a < 3; a++) {
        const float d = p.at[a] - items[i].at[a];
        d2 += d * d;
      }
      if (best < 0 || d2 < best) best = d2;
    }
    return best;
  };
  // One strong copy lowered, of `only` ("" any strong one); false when there is none.
  const auto lower = [&](std::string_view only, const std::string& why) {
    size_t pick = weapons.size();
    float pick_d2 = -1;
    for (size_t k = weapons.size(); k-- > 0;) {
      const Item& it = items[weapons[k]];
      if (tier(weapons[k]) < pf::kStrongTier || (!only.empty() && it.becomes != only)) continue;
      const float d2 = near_strong(weapons[k]);
      if (pick == weapons.size() || (d2 >= 0 && (pick_d2 < 0 || d2 < pick_d2))) {
        pick = k;
        pick_d2 = d2;
      }
    }
    const std::string_view weak = weak_pick();
    if (pick == weapons.size() || weak.empty()) return false;
    Item& it = items[weapons[pick]];
    r.notes.push_back(it.cls + " " + where(it) + ": " + it.becomes + " lowered to " +
                      std::string(weak) + ", " + why +
                      (pick_d2 >= 0 ? ", the copy nearest a strong armour" : ""));
    it.becomes = std::string(weak);
    return true;
  };
  // Too many of one kind: the copies past `strong_same` lowered.
  for (const pf::WeaponTier& w : pf::kWeaponTiers) {
    if (w.game != to || w.tier < pf::kStrongTier || bal.strong_same <= 0) continue;
    const auto copies = [&] {
      int c = 0;
      for (size_t i : weapons) c += items[i].becomes == w.class_name ? 1 : 0;
      return c;
    };
    while (copies() > bal.strong_same &&
           lower(w.class_name,
                 "the map had more than " + std::to_string(bal.strong_same) + " of it")) {
    }
  }
  // Raised: the best weak weapon (first in the map on a tie) to the strong one fewest lie as.
  while (strong_count() < floor) {
    size_t best = weapons.size();
    for (size_t k = 0; k < weapons.size(); k++)
      if (tier(weapons[k]) < pf::kStrongTier &&
          (best == weapons.size() || tier(weapons[k]) > tier(weapons[best])))
        best = k;
    if (best == weapons.size()) break;
    std::string_view pick;
    int fewest = 1 << 30;
    for (const pf::WeaponTier& w : pf::kWeaponTiers) {
      if (w.game != to || w.tier != pf::kStrongTier) continue;
      int there = 0;
      for (size_t i : weapons) there += items[i].becomes == w.class_name ? 1 : 0;
      if (there < fewest) {
        fewest = there;
        pick = w.class_name;
      }
    }
    Item& it = items[weapons[best]];
    r.notes.push_back(it.cls + " " + where(it) + ": " + it.becomes + " raised to " +
                      std::string(pick) + ", the map had too few strong weapons");
    it.becomes = std::string(pick);
  }
  while (strong_count() > cap && lower("", "the map had too many strong weapons")) {
  }
  r.strong = strong_count();
  // Too many of one weak weapon (after the strong ones were lowered into it): the copies past
  // `weak_same`, the last in the map first, laid down as its ammunition's box.
  if (bal.weak_same <= 0) return;
  for (const pf::WeaponTier& w : pf::kWeaponTiers) {
    if (w.game != to || w.tier >= pf::kStrongTier || w.ammo.empty()) continue;
    int seen = 0;
    for (size_t i : weapons) {
      Item& it = items[i];
      if (it.becomes != w.class_name || ++seen <= bal.weak_same) continue;
      r.notes.push_back(it.cls + " " + where(it) + ": " + it.becomes + " laid down as " +
                        std::string(w.ammo) + ", the map had more than " +
                        std::to_string(bal.weak_same) + " of it");
      it.becomes = std::string(w.ammo);
      it.bits = 0;  // the small box
      r.to_ammo++;
    }
  }
}

// The target's sizes whose sum comes nearest `total`, largest first: the fewest pickups on a
// tie, then the sum under the total. `sizes` is largest first; empty for a pool nearer nothing.
std::vector<const pf::PoolOutput*> nearest_sum(const std::vector<const pf::PoolOutput*>& sizes,
                                               int total) {
  std::vector<const pf::PoolOutput*> out;
  if (sizes.empty() || total <= 0) return out;
  const int top = total + sizes.front()->amount;
  constexpr int kNone = 1 << 30;
  std::vector<int> fewest(size_t(top) + 1, kNone);  // pickups that sum to s exactly
  std::vector<int> last(size_t(top) + 1, -1);       // the size the last one is
  fewest[0] = 0;
  for (int sum = 1; sum <= top; sum++)
    for (size_t k = 0; k < sizes.size(); k++) {
      const int a = sizes[k]->amount;
      if (a <= 0 || a > sum || fewest[size_t(sum - a)] == kNone) continue;
      if (fewest[size_t(sum - a)] + 1 < fewest[size_t(sum)]) {
        fewest[size_t(sum)] = fewest[size_t(sum - a)] + 1;
        last[size_t(sum)] = int(k);
      }
    }
  int best = 0;
  for (int sum = 1; sum <= top; sum++) {
    if (fewest[size_t(sum)] == kNone) continue;
    const int off = std::abs(sum - total), was = std::abs(best - total);
    if (off < was || (off == was && fewest[size_t(sum)] < fewest[size_t(best)])) best = sum;
  }
  for (int sum = best; sum > 0; sum -= sizes[size_t(last[size_t(sum)])]->amount)
    out.push_back(sizes[size_t(last[size_t(sum)])]);
  std::stable_sort(out.begin(), out.end(), [](const pf::PoolOutput* x, const pf::PoolOutput* y) {
    return x->amount > y->amount;
  });
  return out;
}

// The pools: health and armour near one another added up and laid down as the target's own
// sizes, the sum nearest the total (profiles/remix.hpp § THE BALANCE).
void lay_pools(std::vector<Item>& items, std::string_view to, const pf::RemixBalance& bal,
               RemixReport& r) {
  const float r2 = bal.pool_radius * bal.pool_radius;
  std::vector<bool> taken(items.size(), false);
  for (size_t i = 0; i < items.size(); i++) {
    if (items[i].pool == nullptr || taken[i]) continue;
    // The pool: every pickup of its kind within the radius of one already in it.
    std::vector<size_t> members{i};
    taken[i] = true;
    for (size_t m = 0; m < members.size(); m++)
      for (size_t j = i + 1; j < items.size(); j++) {
        if (taken[j] || items[j].pool == nullptr || items[j].pool->pool != items[i].pool->pool)
          continue;
        float d2 = 0;
        for (int a = 0; a < 3; a++) {
          const float d = items[j].at[a] - items[members[m]].at[a];
          d2 += d * d;
        }
        if (d2 <= r2) {
          taken[j] = true;
          members.push_back(j);
        }
      }
    int total = 0;
    for (size_t m : members) total += items[m].pool->amount;
    r.pooled += static_cast<int>(members.size());
    for (size_t m : members) items[m].becomes.clear();
    std::vector<const pf::PoolOutput*> sizes;  // the target's sizes, largest first (table order)
    for (const pf::PoolOutput& o : pf::kPoolOutputs)
      if (o.to == to && o.pool == items[i].pool->pool) sizes.push_back(&o);
    const std::vector<const pf::PoolOutput*> picks = nearest_sum(sizes, total);
    std::string laid;
    int sum = 0;
    for (size_t k = 0; k < picks.size(); k++) {
      Item& spot = items[members[k % members.size()]];
      if (k < members.size()) {
        spot.becomes = std::string(picks[k]->class_name);
        spot.bits = picks[k]->bits;
      } else {
        spot.also.emplace_back(std::string(picks[k]->class_name), picks[k]->bits);
      }
      sum += picks[k]->amount;
      r.laid++;
      laid += (laid.empty() ? "" : " + ") + std::to_string(picks[k]->amount);
    }
    if (picks.size() < members.size())
      r.pool_dropped += static_cast<int>(members.size() - picks.size());
    r.pool_total += total;
    r.pool_laid += sum;
    r.notes.push_back(std::to_string(members.size()) + " " + std::string(items[i].pool->pool) +
                      " pickups near " + where(items[i]) + " worth " + std::to_string(total) +
                      " laid down as " + (laid.empty() ? "nothing" : laid));
  }
}

}  // namespace

bool remix_entities(std::string_view text, std::string_view from, std::string_view to,
                    std::string& out, RemixReport* report, std::string& error,
                    const pf::RemixBalance& balance, const pf::RemixPacks& packs) {
  RemixReport mine;
  RemixReport& r = report != nullptr ? *report : mine;
  r = {};
  if (from == to) {
    out.assign(text);
    return true;
  }
  std::vector<ge::progs::EntityBlock> blocks;
  const std::string owned(text);
  if (!ge::progs::parse_entity_text(owned.c_str(), blocks, error)) return false;
  // By role, then the pools, then the weapons weighed.
  std::vector<Item> items;
  for (size_t bi = 0; bi < blocks.size(); bi++) {
    const std::string_view cls = value_of(blocks[bi], "classname");
    if (!pf::is_item_class(cls)) continue;
    Item it;
    it.block = bi;
    it.cls = std::string(cls);
    it.flags = std::atoi(std::string(value_of(blocks[bi], "spawnflags")).c_str());
    std::sscanf(std::string(value_of(blocks[bi], "origin")).c_str(), "%f %f %f", &it.at[0],
                &it.at[1], &it.at[2]);
    it.pool = pf::pool_item(from, to, cls, it.flags);
    if (it.pool == nullptr) {
      const pf::ItemSwap swap = pf::remix_item(from, to, cls, it.flags, packs);
      it.becomes = std::string(swap.becomes);
      it.bits = swap.bits;
      it.by_role = it.becomes;
      if (swap.known) it.pack = pf::pack_spawn(from, to, cls, it.flags, packs);
    }
    items.push_back(std::move(it));
  }
  r.items = static_cast<int>(items.size());
  lay_pools(items, to, balance, r);
  balance_weapons(items, to, balance, r);
  // The played pack's own weapon where the balance left the role's base weapon standing.
  for (Item& it : items)
    if (it.pack != nullptr && !it.becomes.empty() && it.becomes == it.by_role) {
      it.becomes = std::string(it.pack->class_name);
      it.bits = it.pack->bits;
    }
  std::vector<const Item*> by_block(blocks.size(), nullptr);
  for (const Item& it : items) {
    by_block[it.block] = &it;
    count(r, it.cls, it.becomes);
    for (const auto& more : it.also) count(r, it.cls, more.first);
    (it.becomes.empty() ? r.dropped : r.swapped)++;
  }
  out.clear();
  out.reserve(text.size());
  for (size_t bi = 0; bi < blocks.size(); bi++) {
    ge::progs::EntityBlock& b = blocks[bi];
    const Item* it = by_block[bi];
    if (it == nullptr) {
      write_block(b, out);
      continue;
    }
    if (it->becomes.empty()) continue;
    const int32_t now = (it->flags & ~pf::kItemBits) | it->bits;
    bool has_flags = false;
    for (auto& [k, v] : b.pairs) {
      if (k == "classname") v = it->becomes;
      if (k == "spawnflags") {
        v = std::to_string(now);
        has_flags = true;
      }
    }
    if (!has_flags && now != 0) b.pairs.emplace_back("spawnflags", std::to_string(now));
    // The middle of its floor kept (profiles::item_foot), a little above it.
    const float* was = pf::item_foot(from, it->cls);
    const float* is = pf::item_foot(to, it->becomes);
    if (was != nullptr && is != nullptr) {
      float at[3];
      for (int a = 0; a < 3; a++) at[a] = it->at[a] + was[a] - is[a];
      at[2] += pf::kFootLift;
      char place[96];
      std::snprintf(place, sizeof place, "%g %g %g", static_cast<double>(at[0]),
                    static_cast<double>(at[1]), static_cast<double>(at[2]));
      for (auto& [k, v] : b.pairs)
        if (k == "origin") v = place;
    }
    write_block(b, out);
    // A pool's further pickups stacked on the spot, each its own block.
    for (const auto& [cls, bits] : it->also) {
      ge::progs::EntityBlock more = b;
      const int32_t f = (it->flags & ~pf::kItemBits) | bits;
      bool flagged = false;
      for (auto& [k, v] : more.pairs) {
        if (k == "classname") v = cls;
        if (k == "spawnflags") {
          v = std::to_string(f);
          flagged = true;
        }
      }
      if (!flagged && f != 0) more.pairs.emplace_back("spawnflags", std::to_string(f));
      write_block(more, out);
    }
  }
  return true;
}

std::string remix_line(const RemixReport& r, std::string_view to) {
  const ge::classic::content::Profile* p = ge::classic::content::find_profile(to);
  const std::string whose = p != nullptr ? std::string(p->what) : std::string(to);
  const int unmatched = r.dropped - r.pool_dropped;
  std::string line =
      "Classic remix: the map's " + std::to_string(r.items) + " items swapped for " + whose + "'s";
  if (r.pooled > 0)
    line +=
        ", " + std::to_string(r.pooled) + " small pickups gathered into " + std::to_string(r.laid);
  if (unmatched > 0) line += ", " + std::to_string(unmatched) + " with no match left out";
  if (r.strong != r.strong_by_role)
    line += ", the weapons rebalanced to " + std::to_string(r.strong) + " strong of " +
            std::to_string(r.weapons);
  line += ".";
  return line;
}

bool open_remix(RemixFiles& r, const RemixState& state, std::string_view played,
                const std::string& basedir, const std::string& game, std::string& error) {
  const pf::RemixBalance keep = r.balance;
  r = RemixFiles{};
  r.balance = keep;
  r.played = std::string(played);
  if (!state.on) return true;
  const ge::classic::content::Profile* other = ge::classic::content::find_profile(state.other);
  const ge::classic::content::Profile* mine = ge::classic::content::find_profile(played);
  if (other == nullptr || mine == nullptr) {
    error = "Classic remix does not know the game " + state.other + ".";
    return false;
  }
  std::string why;
  SearchPath base, own;
  if (!open_game_dir(state.other_basedir, "", base, why, *other) ||
      !open_game_dir(basedir, game, own, why, *mine)) {
    error = "Classic remix could not open the games' files: " + why;
    r.files = {};
    return false;
  }
  // The other game's mission packs first (`cr_expansions`), under its base game, so only what the
  // packs alone hold (their maps) comes from them; then the played game's over both.
  if (state.expansions)
    for (const ge::classic::content::MissionPack& p : other->packs) {
      const std::string dir = pack_folder(state.other_basedir, p.folder);
      if (!dir.empty() && !ge::vfs::add_game(&r.files.vfs, state.other_basedir, dir, &why,
                                             load_order_of(*other).layout)) {
        error = "Classic remix could not open the games' files: " + why;
        r.files = {};
        return false;
      }
    }
  r.other_sources = r.files.vfs.sources.size() + base.vfs.sources.size();
  std::vector<ge::vfs::Source> sources = std::move(base.vfs.sources);
  for (ge::vfs::Source& src : own.vfs.sources) sources.push_back(std::move(src));
  for (const ge::classic::content::MissionPack& p : mine->packs)
    if (state.expansions && lower_ascii(game) == p.folder) r.pack = std::string(p.folder);
  for (ge::vfs::Source& src : sources) {  // the other's base, then the played game's over it
    const bool ok =
        src.kind == ge::vfs::SourceKind::directory
            ? ge::vfs::add_directory(&r.files.vfs, src.path, src.game, &why)
            : ge::vfs::add_archive(&r.files.vfs, src.path, std::move(src.bytes), src.game, &why);
    if (!ok) {
      error = "Classic remix could not open the games' files: " + why;
      r.files = {};
      return false;
    }
  }
  r.files.folder = own.folder;
  r.state = state;
  return true;
}

std::string open_remix_for(RemixFiles& r, const RemixSettings& s, const BaseGame& base,
                           std::string_view played, const std::string& basedir,
                           const std::string& game) {
  const RemixState st = remix_check(s, played, known_games(base, played, basedir));
  std::string why;
  if (!open_remix(r, st, played, basedir, game, why)) return why;
  if (!st.on) return st.why;
  const ge::classic::content::Profile* other = ge::classic::content::find_profile(st.other);
  return "Classic remix is on: " + std::string(other != nullptr ? other->what : st.other) +
         "'s maps can be played too.";
}

bool remix_monsters(std::string_view text, std::string_view played, std::string_view to,
                    std::string& out, RemixReport* report, std::string& error) {
  std::vector<ge::progs::EntityBlock> blocks;
  const std::string owned(text);
  if (!ge::progs::parse_entity_text(owned.c_str(), blocks, error)) return false;
  out.clear();
  out.reserve(text.size());
  for (ge::progs::EntityBlock& b : blocks) {
    for (auto& [k, v] : b.pairs) {
      if (k != "classname" || !pf::is_matched_monster(v)) continue;
      std::string_view becomes = pf::monster_as(v, to);
      if (!pf::runs_monster(played, becomes)) becomes = pf::monster_as(v, played);
      if (becomes == v) break;
      if (report != nullptr) count(*report, v, becomes);
      v = std::string(becomes);
      break;
    }
    write_block(b, out);
  }
  return true;
}

namespace {

// `m`'s monsters made `remix`'s (`cr_monsters`); the line saying so added to `said`.
bool monsters_of(LoadedMap& m, const RemixFiles& remix, std::string& error, std::string* said) {
  const std::string_view to =
      remix.monsters.empty() ? std::string_view(remix.played) : remix.monsters;
  RemixReport rep;
  std::string text;
  if (!remix_monsters(m.spec.entities, remix.played, to, text, &rep, error)) return false;
  if (rep.swaps.empty()) return true;
  if (m.spec.brushes != nullptr && m.spec.brushes->entity_text == m.spec.entities) {
    auto b = std::make_shared<ge::brush::Map>(*m.spec.brushes);
    if (!ge::brush::parse_entities(text, &b->entities, &error)) return false;
    b->entity_text = text;
    m.spec.brushes = std::move(b);
  }
  m.spec.entities = std::move(text);
  int n = 0;
  for (const RemixSwap& s : rep.swaps) n += s.count;
  if (said != nullptr)
    *said += (said->empty() ? "" : " ") + std::to_string(n) + " monsters swapped by classic remix.";
  return true;
}

}  // namespace

std::unique_ptr<LoadedMap> load_remixed_map(const SearchPath& files, const std::string& name,
                                            const RemixFiles* remix, std::string& error,
                                            std::string* said) {
  std::unique_ptr<LoadedMap> own = load_named_map(files, name, error);
  if (own && remix != nullptr && remix->state.on && name != "arena" &&
      !monsters_of(*own, *remix, error, said))
    return nullptr;
  if (own || remix == nullptr || !remix->state.on || name == "arena") return own;
  std::string why;
  std::unique_ptr<LoadedMap> m = load_named_map(remix->files, name, why);
  if (!m) return nullptr;  // the played game's own refusal stands
  const ge::classic::content::Profile* mine = ge::classic::content::find_profile(remix->played);
  const std::string whose = mine != nullptr ? std::string(mine->what) : remix->played;
  // Quake II's rules trace brushes: a map of the classic family is given them, its point
  // tree's cells made brushes (brush/cells.hpp).
  std::shared_ptr<ge::brush::Map> cells;
  if (m->spec.brushes == nullptr && remix->played != "q1") {
    if (!m->from_file) {
      error = "Classic remix cannot play " + name + " in " + whose + ".";
      return nullptr;
    }
    cells = std::make_shared<ge::brush::Map>(m->bsp.map);
    ge::brush::cells_as_brushes(*cells);
  }
  RemixReport rep;
  std::string text;
  if (!remix_entities(m->spec.entities, remix->state.other, remix->played, text, &rep, why,
                      remix->balance, {remix->state.expansions, remix->pack})) {
    error = "Classic remix could not read " + name + "'s items: " + why;
    return nullptr;
  }
  if (cells) {
    if (!ge::brush::parse_entities(text, &cells->entities, &why)) {
      error = "Classic remix could not read " + name + "'s items: " + why;
      return nullptr;
    }
    cells->entity_text = text;
    m->spec.brushes = std::move(cells);
  }
  m->spec.entities = std::move(text);
  m->from_game = remix->state.other;
  m->program_rules = m->spec.brushes != nullptr && remix->played == "q1";
  if (said != nullptr) *said = remix_line(rep, remix->played);
  if (!monsters_of(*m, *remix, error, said)) return nullptr;
  return m;
}

}  // namespace shooters_edge::client
