// Classic remix's settings and its check (remix.hpp): the cr_ settings, the two-full-games check,
// what is worn of which game, the lines told and the held weapons worn.
//
// ge:summary Classic remix: the cr_ settings, the two-full-games check, what is worn
// ge:keywords remix cr_enabled cr_items remix_check worn_arsenal remix_dress tell_remix
// ge:keywords lent_arsenal load_worn_held cr_crosshair cr_hurt cr_hitsound hitsound hit-beep
// ge:skill shooter enhance
// ge:test tests/shooters_edge_remix_test.cpp
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/remix/remix_names.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <memory>
#include <system_error>

#include "bsp/cells.hpp"
#include "bsp/read.hpp"
#include "quakec/entity_text.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/game_folder.hpp"
#include "shooters_edge/client/content/load_order.hpp"
#include "shooters_edge/client/held/glass_edges.hpp"
#include "shooters_edge/client/held/held.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/remix/remix_borrowed.hpp"
#include "shooters_edge/profiles/lent_remix.hpp"
#include "shooters_edge/profiles/remix.hpp"
#include "shooters_edge/profiles/remix_monsters.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::client {

namespace pf = shooters_edge::profiles;

// Whose monsters, by a game's id as fs_basegame and SELECT GAME know it: Return to Castle
// Wolfenstein's stand in Quake's and Quake II's campaigns, theirs in its own.
constexpr std::string_view kMonsterValues =
    "\"\": the played game's own (the default); q1: Quake's; q2: Quake II's; rtcw: Return to "
    "Castle Wolfenstein's";

// Every game's sounds are paired with every other's.
constexpr std::string_view kSoundValues =
    "\"\": the played game's own (the default); q1: Quake's; q2: Quake II's; q3: Quake III "
    "Arena's; rtcw: Return to Castle Wolfenstein's";

// Every game's weapons, items, figures, menu and crosshairs are drawn in every other's.
constexpr std::string_view kItemsValues =
    "\"\": the played game's own (the default); q1: Quake's; q2: Quake II's; q3: Quake III "
    "Arena's; rtcw: Return to Castle Wolfenstein's; se: Shooter's "
    "Edge's own weapons, ammunition, armour and health, in Quake and "
    "QuakeWorld, with no second game needed";
constexpr std::string_view kEveryGameValues =
    "\"\": the played game's own (the default); q1: Quake's; q2: Quake II's; q3: Quake III "
    "Arena's; rtcw: Return to Castle Wolfenstein's";

// cr_physics names a game by its body alone, so a game with no content loaded may be named too.
constexpr std::string_view kPhysicsValues =
    "\"\": the played game's own (the default); q1: Quake's; q2: Quake II's; q3: Quake III "
    "Arena's; rtcw: Return to Castle Wolfenstein's, slower on foot and in no hurry to jump again";

// cr_player_collision names a game by its boxes alone, so a game with no content loaded may be
// named too; Quake's body never crouches.
constexpr std::string_view kBodyValues =
    "\"\": the played game's own (the default); q1: Quake's, which never crouches; q2: Quake "
    "II's; q3: Quake III Arena's; rtcw: Return to Castle Wolfenstein's, the widest and tallest";

// The announcer and the awards are Quake III Arena's alone: the other games have neither.
constexpr std::string_view kVoiceValues =
    "\"\": the played game's own (the default: none in Quake or Quake II); q3: Quake III "
    "Arena's";

// The blood on the view and the hit beep are Quake III Arena's alone: Quake and Quake II have
// neither.
constexpr std::string_view kHurtValues =
    "\"\": the played game's own (the default: none in Quake or Quake II); q3: Quake III "
    "Arena's";

// The grapple and the techs are Quake II's capture the flag's alone.
constexpr std::string_view kFlagValues =
    "\"\": the played game's own rules (the default); q2: Quake II's, whose capture the flag must "
    "be installed";

constexpr std::string_view kMenuValues =
    "\"\": the played game's own (the default); se: Shooter's Edge's, in every game and with "
    "cr_enabled 0 too; q1: Quake's; q2: Quake II's; q3: Quake III Arena's; rtcw: Return to Castle "
    "Wolfenstein's";

void bind_remix(ge::console::Cvars& cvars, RemixSettings* out) {
  // The server's settings (M18u13c): the window's own match plays them and tells them to everyone
  // who joins (`remix_info_lines`); kept in the player's config for the next match hosted.
  constexpr uint32_t kServerSetting =
      ge::console::kServer | ge::console::kServerInfo | ge::console::kArchive;
  cvars.bind({.name = "cr_enabled",
              .fallback = "0",
              .flags = kServerSetting,
              .help = "Whether classic remix is on: one classic game played with another's maps "
                      "and items, which needs two classic games loaded as full games, or with "
                      "Shooter's Edge's own items (cr_items se), which needs only the one.",
              .kind = ge::console::CvarKind::boolean,
              .values = "0: each game plays with its own maps and items alone (the default); 1: "
                        "the other full games' maps load too, and cr_items may swap the items"},
             &out->enabled);
  cvars.bind(
      {.name = "cr_items",
       .fallback = "",
       .flags = kServerSetting,
       .help = "Whose items a map is played with under classic remix, from the next map; "
               "the HUD follows them. Return to Castle Wolfenstein takes the others' "
               "weapons only, fired from its own guns; with se there, its things look and sound "
               "like ours and its rules stay.",
       .kind = ge::console::CvarKind::text,
       .values = kItemsValues,
       .related = "cr_monsters cr_player cr_sounds"},
      &out->items);
  cvars.bind({.name = "cr_player",
              .fallback = "",
              .flags = kServerSetting,
              .help = "Whose figure the players are drawn as under classic remix.",
              .kind = ge::console::CvarKind::text,
              .values = kEveryGameValues,
              .related = "cr_items cr_sounds cr_player_collision"},
             &out->player);
  cvars.bind({.name = "cr_player_collision",
              .fallback = "",
              .flags = kServerSetting,
              .help = "Whose boxes the players stand, crouch and lie dead in under classic remix, "
                      "so they fit through the gaps and under the ceilings that game's players "
                      "would, from the next map.",
              .kind = ge::console::CvarKind::text,
              .values = kBodyValues,
              .related = "cr_player cr_physics"},
             &out->collision);
  cvars.bind({.name = "cr_physics",
              .fallback = "",
              .flags = kServerSetting,
              .help = "Whose movement the players run, jump and strafe with under classic remix, "
                      "and whose collision carries them along walls, up steps and onto the "
                      "ground.",
              .kind = ge::console::CvarKind::text,
              .values = kPhysicsValues,
              .related = "cr_items"},
             &out->physics);
  cvars.bind({.name = "cr_sounds",
              .fallback = "",
              .flags = kServerSetting,
              .help = "Whose sounds a match is heard with under classic remix: the shots, blasts, "
                      "pickups and the players' jumps, pain and deaths. Items worn from another "
                      "game (cr_items) keep that game's sounds unless this names one.",
              .kind = ge::console::CvarKind::text,
              .values = kSoundValues,
              .related = "cr_items cr_player"},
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
  cvars.bind(
      {.name = "cr_bots",
       .fallback = "",
       .flags = kServerSetting,
       .help = "Whose bots play a match under classic remix: Quake III Arena's own bots, "
               "each with its character, skill and chat, join as guests, wearing this "
               "match's bodies and weapons and picking up its items, from the next map. Return "
               "to Castle Wolfenstein's matches always play with their own bots.",
       .kind = ge::console::CvarKind::text,
       .values = "\"\": the played game's own bots (the default); q3: Quake III Arena's",
       .related = "cr_items cr_physics cl_bots"},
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
                      "attacks, speed and sounds, from the next map.",
              .kind = ge::console::CvarKind::text,
              .values = kMonsterValues,
              .related = "cr_monsters_match cr_items cr_expansions"},
             &out->monsters);
  cvars.bind({.name = "cr_monsters_match",
              .fallback = "1",
              .flags = kServerSetting,
              .help = "Whether another game's monsters are as hard as the ones they replace under "
                      "classic remix: they have those ones' health and do as much harm, from the "
                      "next map.",
              .kind = ge::console::CvarKind::boolean,
              .values = "0: each monster keeps its own game's health and damage; 1: those of the "
                        "monster whose place it takes (the default)",
              .related = "cr_monsters"},
             &out->monsters_match);
  cvars.bind({.name = "cr_menu",
              .fallback = "",
              .flags = ge::console::kArchive,
              .help = "Whose menus are drawn, at once: Shooter's Edge's own in any game, or under "
                      "classic remix another game's, with its pictures, titles and cursor, "
                      "the console's background, and the letters the menu and the console are "
                      "written in (the status bar's counts too, in Quake's and Quake II's). The "
                      "pages and their settings stay the played game's.",
              .kind = ge::console::CvarKind::text,
              .values = kMenuValues,
              .related = "cr_enabled cr_items cr_sounds"},
             &out->menu);
  cvars.bind({.name = "cr_crosshair",
              .fallback = "",
              .flags = ge::console::kArchive,
              .help = "Whose crosshairs are drawn under classic remix, each at its own size in its "
                      "own colours: the played game's crosshair setting picks among that game's "
                      "marks, its size, colour and place settings still apply.",
              .kind = ge::console::CvarKind::text,
              .values = kEveryGameValues,
              .related = "cr_menu crosshair"},
             &out->crosshair);
  cvars.bind({.name = "cr_hurt",
              .fallback = "",
              .flags = ge::console::kArchive,
              .help = "Whose blood splashes on your view when you are hurt under classic remix: "
                      "Quake III Arena's, a red splash toward where the blow came from, as large "
                      "as the blow was hard, fading over half a second.",
              .kind = ge::console::CvarKind::text,
              .values = kHurtValues,
              .related = "cr_hitsound cr_announcer"},
             &out->hurt);
  cvars.bind({.name = "cr_hitsound",
              .fallback = "",
              .flags = ge::console::kArchive,
              .help = "Whose beep you hear when your shot hurts someone under classic remix: "
                      "Quake III Arena's hit sound, once a frame your shots land in.",
              .kind = ge::console::CvarKind::text,
              .values = kHurtValues,
              .related = "cr_hurt cr_announcer"},
             &out->hitsound);
  cvars.bind({.name = "cr_grapple",
              .fallback = "",
              .flags = kServerSetting,
              .help = "Whose grapple the players have under classic remix, a hook on a cable that "
                      "draws them to what it bites, thrown and held by the key of +hook, from the "
                      "next map.",
              .kind = ge::console::CvarKind::text,
              .values = kFlagValues,
              .related = "cr_techs cr_items +hook"},
             &out->grapple);
  cvars.bind({.name = "cr_techs",
              .fallback = "",
              .flags = kServerSetting,
              .help = "Whose techs lie on the map under classic remix, lasting powers of which a "
                      "player carries one until he falls, from the next map: half the harm taken, "
                      "twice the harm done, weapons twice as fast, or health that grows back.",
              .kind = ge::console::CvarKind::text,
              .values = kFlagValues,
              .related = "cr_grapple cr_items"},
             &out->techs);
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
    // Every game installed: its maps, and what the settings take of it.
    if (g.basedir.empty() || !check_game_folder(g.basedir, &found, &why, p)) continue;
    g.basedir = found;
    g.edition = edition_of(found, p);
    out.push_back(std::move(g));
  }
  return out;
}

namespace {

// Whether the game `id`'s files and maps may be the other game's (game_folder.hpp's `remixes`).
bool remixed_in(std::string_view id) {
  const ge::classic::content::Profile* p = ge::classic::content::find_profile(id);
  return p != nullptr && remixes(*p);
}

}  // namespace

bool asks_others(const RemixSettings& s) {
  RemixSettings rest = s;
  if (asks_ours(s)) rest.items.clear();
  rest.menu = other_menu(s);
  for (const std::string* part :
       {&rest.items, &rest.player, &rest.physics, &rest.collision, &rest.sounds, &rest.monsters,
        &rest.menu, &rest.crosshair, &rest.announcer, &rest.awards, &rest.bots, &rest.hurt,
        &rest.hitsound, &rest.grapple, &rest.techs})
    if (!part->empty()) return true;
  return !asks_ours(s);  // `cr_enabled 1` alone asks for the other games' maps
}

std::string flag_install(const RemixSettings& s, std::span<const KnownGame> games,
                         std::string& why) {
  if (!asks_flag_things(s)) return "";
  // The grapple alone, as ours, needs none of those files where they are missing.
  const bool ours = asks_ours(s) && s.techs.empty();
  for (const KnownGame& g : games) {
    std::error_code ec;
    if (g.id == "q2" && !g.basedir.empty() &&
        std::filesystem::is_directory(std::filesystem::path(g.basedir) / kFlagFolder, ec))
      return g.basedir;
  }
  if (ours) return "";
  why =
      "The grapple and the techs stay out: they come with Quake II's capture the flag, the folder "
      "ctf beside baseq2 in Quake II's own.";
  return "";
}

RemixState remix_check(const RemixSettings& s, std::string_view played,
                       std::span<const KnownGame> games) {
  RemixState st;
  if (!s.enabled) return st;
  bool played_full = false, found = false;
  const KnownGame* other = nullptr;
  for (const KnownGame& g : games) {
    if (profiles::find_game(g.id) == nullptr) continue;  // a game this shell only reads files of
    if (g.id == played) {
      found = true;
      played_full = played_full || g.edition == Edition::full;
    } else if (g.edition == Edition::full &&
               (other == nullptr || (!remixed_in(other->id) && remixed_in(g.id)))) {
      other = &g;  // a game whose matches are its own server's is the other one when alone
    }
  }
  const ge::classic::content::Profile* mine = ge::classic::content::find_profile(played);
  const std::string name = mine != nullptr ? std::string(mine->what) : std::string(played);
  if (!found) {  // the title, with no game's files yet
    st.why = "Classic remix starts with a game: load one in SELECT GAME.";
    return st;
  }
  if (!played_full && !asks_others(s)) return st;
  if (!played_full) {
    st.why = "Classic remix needs the full game: " + name + " is loaded from its " +
             "shareware or demo files. Load its full game in SELECT GAME.";
    return st;
  }
  if (other == nullptr && !asks_others(s)) return st;  // ours alone needs no second game
  if (other == nullptr) {
    st.why =
        "Classic remix needs a second classic game loaded as a full game. Load one in SELECT "
        "GAME.";
    return st;
  }
  st.on = true;
  st.other = other->id;
  st.other_basedir = other->basedir;
  for (const KnownGame& g : games)
    if (g.id != played && g.id != other->id && g.edition == Edition::full &&
        profiles::find_game(g.id) != nullptr)
      st.more.push_back(g);
  st.expansions = s.expansions;
  st.flag_basedir = flag_install(s, games, st.why);
  return st;
}

std::string_view items_game(const RemixSettings& s, std::string_view played) {
  for (const ge::classic::content::Profile& p : ge::classic::content::kProfiles)
    if (p.id == s.items) return p.id;
  return played;  // "" or an id no game has: the played game's own
}

const profiles::RemixArsenal* lent_arsenal(std::string_view played, std::string_view items) {
  const profiles::LentPlaces* at = profiles::lent_places(played, items);
  const ge::classic::LentThings* things = at != nullptr ? server::lent_things(items) : nullptr;
  if (things == nullptr) return nullptr;
  // Made once a pair and kept: what is worn is told apart by its row's address.
  static std::map<std::pair<const profiles::LentPlaces*, const ge::classic::LentThings*>,
                  std::unique_ptr<profiles::LentRemix>>
      made;
  std::unique_ptr<profiles::LentRemix>& own = made[{at, things}];
  if (own == nullptr) own = profiles::lent_remix(*at, *things);
  return &own->row;
}

const profiles::RemixArsenal* worn_arsenal(const RemixSettings& s, const RemixState& state,
                                           std::string_view played) {
  if (!state.on) return nullptr;
  const std::string_view items = items_game(s, played);
  const profiles::RemixArsenal* row = profiles::remix_arsenal(played, items);
  return row != nullptr ? row : lent_arsenal(played, items);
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
  of_models.items = s.player;
  return profiles::remix_figure(played, items_game(of_models, played));
}

const profiles::RemixPhysics* worn_physics(const RemixSettings& s, const RemixState& state,
                                           std::string_view played) {
  if (!state.on) return nullptr;
  // A body needs none of its game's content, so the table answers for every game it has a row for.
  return profiles::remix_physics(played, s.physics);
}

std::string_view worn_body(const RemixSettings& s, const RemixState& state, std::string_view played,
                           bool mod_rules) {
  // A mod's own rules size their own players; a body needs none of its game's content.
  if (!state.on || mod_rules || s.collision == played) return {};
  const ge::shooter::BodyBoxes* body = ge::shooter::body_boxes(s.collision);
  return body != nullptr ? body->id : std::string_view();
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
  if (next.pack_rules && !content.pack_module.empty()) return true;    // a pack's own rules
  const bool campaign = listen_rules_set(next) ? wants_campaign(next)  // start_map's rule
                                               : unasked_rules(next) == "deathmatch 0";
  return campaign && content.campaign != nullptr && !r.pack.empty();
}

namespace {

// The game whose grapple or techs a match has, `asked` by its setting: a mod's rules keep their
// own. `ours`: what it takes is ours to draw and to sound (`cr_items se`), and needs no files.
std::string_view flag_things_of(std::string_view asked, const RemixFiles& r,
                                std::string_view played, bool ours) {
  const bool there = r.state.on && (ours || !r.state.flag_basedir.empty()) && !r.mod_rules;
  // The rules that throw the hook and lay the techs down.
  const bool plays = played == "q1" || played == "q2" || played == "q3" || played == "rtcw";
  return there && plays && asked == "q2" ? "q2" : std::string_view();
}

}  // namespace

bool remix_dress(RemixFiles& r, const RemixSettings& asked, std::string_view played) {
  const RemixSettings s = remix_there(asked, r.state, played);
  const profiles::RemixArsenal* worn = r.mod_rules ? nullptr : worn_arsenal(s, r.state, played);
  const profiles::RemixLooks* looks = r.mod_rules ? nullptr : worn_looks(s, r.state, played);
  const profiles::RemixArms* arms =
      r.mod_rules || !r.state.on ? nullptr : profiles::remix_arms(played, items_game(s, played));
  if (const ClientModule* rules = client_module(played); arms == nullptr && !r.mod_rules &&
                                                         r.state.on && rules != nullptr &&
                                                         rules->lent_arms != nullptr)
    arms = rules->lent_arms(items_game(s, played));
  // A mission pack's own program keeps its rules, and a server that plays one says so.
  const bool drawn = s.items_drawn || (r.mod_rules && !r.pack.empty());
  const profiles::OwnRemix* ours = !asks_ours(s) ? nullptr
                                   : drawn       ? profiles::own_drawn(played)
                                   : r.mod_rules ? nullptr
                                                 : profiles::own_remix(played);
  const profiles::RemixFigure* figure = worn_figure(s, r.state, played);
  const profiles::RemixPhysics* physics =
      r.mod_rules && !s.over_mods ? nullptr : worn_physics(s, r.state, played);
  const std::string_view heard = heard_game(s, r.state, played);
  RemixSettings of_monsters = s;
  of_monsters.sounds = s.monsters;
  const std::string_view monsters = heard_game(of_monsters, r.state, played);
  RemixSettings of_menu = s;
  of_menu.sounds = other_menu(s);
  const std::string_view menu = heard_game(of_menu, r.state, played);
  const std::string_view charset = menu;  // the menu's game writes its letters too
  RemixSettings of_crosshair = s;
  of_crosshair.sounds = s.crosshair;
  const std::string_view crosshair = heard_game(of_crosshair, r.state, played);
  const std::string_view voice = voice_game(s.announcer, r.state, played);
  const std::string_view awards = voice_game(s.awards, r.state, played);
  const std::string_view bots = voice_game(s.bots, r.state, played);
  const std::string_view hurt = voice_game(s.hurt, r.state, played);
  const std::string_view hitsound = voice_game(s.hitsound, r.state, played);
  const std::string_view grapple = flag_things_of(s.grapple, r, played, asks_ours(s));
  const std::string_view techs = flag_things_of(s.techs, r, played, false);
  const std::string_view body = worn_body(s, r.state, played, r.mod_rules);
  // Another game's things are taken with its sounds, unless `cr_sounds` names a third game's.
  const bool things = (worn != nullptr || looks != nullptr || arms != nullptr) &&
                      (s.sounds.empty() || items_game(s, played) == heard);
  if (worn == r.worn && looks == r.looks && arms == r.arms && ours == r.ours &&
      figure == r.figure && physics == r.physics && heard == r.heard && monsters == r.monsters &&
      s.monsters_match == r.monsters_match && menu == r.menu && charset == r.charset &&
      crosshair == r.crosshair && voice == r.voice && awards == r.awards && bots == r.bots &&
      body == r.body && hurt == r.hurt && hitsound == r.hitsound && grapple == r.grapple &&
      techs == r.techs && things == r.things_heard)
    return false;
  r.body = body;
  r.hurt = hurt;
  r.hitsound = hitsound;
  r.grapple = grapple;
  r.techs = techs;
  r.bots = bots;
  r.voice = voice;
  r.awards = awards;
  r.heard = heard;
  r.things_heard = things;
  r.monsters = monsters;
  r.monsters_match = s.monsters_match;
  r.menu = menu;
  r.charset = charset;
  r.crosshair = crosshair;
  if (r.played.empty()) r.played = std::string(played);
  r.worn = worn;
  r.looks = looks;
  r.arms = arms;
  r.ours = ours;
  r.figure = figure;
  r.physics = physics;
  return true;
}

namespace {

// The game whose monsters Return to Castle Wolfenstein's campaign wears over its own people, for
// its server's `sv_monsters`; "" its own.
std::string_view monsters_worn_over(const RemixFiles& r) {
  const bool worn = r.state.on && !r.mod_rules && r.monsters != r.played;
  return worn && profiles::lends_monsters(r.monsters) ? r.monsters : std::string_view();
}

}  // namespace

std::vector<std::string> worn_lines(const RemixFiles& r, const std::vector<std::string>& own) {
  std::vector<std::string> lines = r.worn != nullptr ? profiles::arsenal_lines(r.worn->arsenal)
                                   : r.ours != nullptr && !r.ours->drawn
                                       ? profiles::own_remix_lines(*r.ours)
                                       : own;
  if (r.worn != nullptr && r.worn->by_row) lines.emplace_back("set arsenal_by_row 1");
  for (std::string& line : worn_name_lines(r)) lines.push_back(std::move(line));
  if (r.looks != nullptr) lines.push_back("set sv_wear \"" + std::string(r.looks->items) + "\"");
  if (r.arms != nullptr) lines.push_back("set sv_wear \"" + std::string(r.arms->items) + "\"");
  if (r.physics != nullptr)
    for (const std::string_view line : r.physics->lines) lines.emplace_back(line);
  if (!r.body.empty()) lines.push_back("set sv_body \"" + std::string(r.body) + "\"");
  if (const std::string_view worn = monsters_worn_over(r);
      !worn.empty() && !profiles::renames_monsters(r.played))
    lines.push_back("set sv_monsters \"" + std::string(worn) + "\"");
  if (!r.grapple.empty()) lines.push_back("set sv_grapple \"" + std::string(r.grapple) + "\"");
  if (!r.techs.empty()) lines.push_back("set sv_techs \"" + std::string(r.techs) + "\"");
  // Another game's sounds on rules without footsteps: theirs too, at each stride of a run.
  if ((r.heard == "q2" && r.played != "q2") ||
      ((r.heard == "rtcw" || r.heard == "q3") && r.played == "q1"))
    lines.emplace_back("set g_footsteps 1");
  return lines;
}

std::vector<std::pair<std::string, std::string>> own_server_remix(const RemixFiles& r) {
  const bool dressed = r.state.on && !r.mod_rules;
  const std::string_view wear = r.ours != nullptr && r.ours->worn ? ge::classic::kOwnThings
                                : !dressed                        ? std::string_view()
                                : r.arms != nullptr               ? r.arms->items
                                : r.looks != nullptr              ? r.looks->items
                                                                  : std::string_view();
  const std::string_view physics =
      r.state.on && r.physics != nullptr ? r.physics->physics : std::string_view();
  std::vector<std::pair<std::string, std::string>> out = {
      {"sv_wear", std::string(wear)},
      {"sv_physics", std::string(physics)},
      {"sv_body", std::string(r.state.on ? r.body : std::string_view())},
      {"sv_grapple", std::string(r.state.on ? r.grapple : std::string_view())},
      {"sv_techs", std::string(r.state.on ? r.techs : std::string_view())},
      {"cr_enabled", r.state.on ? "1" : "0"},
      {"cr_expansions", r.state.expansions ? "1" : "0"}};
  // A game that draws ours and keeps its rules: its server says so to who joins.
  if (r.played == "rtcw")
    out.emplace_back("cr_items_look", r.ours != nullptr && r.ours->drawn ? ge::classic::kOwnThings
                                                                         : std::string_view());
  if (!profiles::renames_monsters(r.played)) {
    out.emplace_back("sv_monsters", std::string(monsters_worn_over(r)));
    out.emplace_back("cr_monsters_match", r.monsters_match ? "1" : "0");
  }
  // The installs whose maps the server may play, each by the setting that names it.
  if (!r.state.on) return out;
  out.emplace_back(basedir_setting(r.state.other), r.state.other_basedir);
  for (const KnownGame& g : r.state.more) out.emplace_back(basedir_setting(g.id), g.basedir);
  return out;
}

std::vector<std::pair<std::string, std::string>> own_server_remix(const RemixSettings& s,
                                                                  std::string_view played,
                                                                  std::span<const KnownGame> games,
                                                                  bool mod_rules) {
  RemixFiles r;
  r.played = std::string(played);
  r.mod_rules = mod_rules;
  r.state = remix_check(s, played, games);
  remix_dress(r, s, played);
  return own_server_remix(r);
}

std::vector<std::string> remix_info_lines(const RemixFiles& r) {
  std::vector<std::string> out;
  if (!r.state.on && r.ours == nullptr) return out;
  out.emplace_back("serverinfo cr_enabled 1");
  const auto tell = [&](std::string_view key, std::string_view game) {
    if (!game.empty() && game != r.played)
      out.push_back("serverinfo " + std::string(key) + " " + std::string(game));
  };
  const bool drawn = r.ours != nullptr && r.ours->drawn;  // not in the rules: told apart
  tell("cr_items", r.worn != nullptr             ? r.worn->items
                   : r.looks != nullptr          ? r.looks->items
                   : r.arms != nullptr           ? r.arms->items
                   : r.ours != nullptr && !drawn ? ge::classic::kOwnThings
                                                 : std::string_view());
  tell("cr_items_look", drawn ? ge::classic::kOwnThings : std::string_view());
  tell("cr_player", r.figure != nullptr ? r.figure->player : std::string_view());
  tell("cr_physics", r.physics != nullptr ? r.physics->physics : std::string_view());
  tell("cr_player_collision", r.body);
  tell("cr_sounds", r.heard);
  tell("cr_monsters", r.monsters);
  if (!r.monsters_match) out.emplace_back("serverinfo cr_monsters_match 0");
  tell("cr_announcer", r.voice);
  tell("cr_awards", r.awards);
  tell("cr_bots", r.bots);
  // Told by a Quake II server too: only its capture the flag has them by its own rules.
  if (!r.grapple.empty()) out.push_back("serverinfo cr_grapple " + std::string(r.grapple));
  if (!r.techs.empty()) out.push_back("serverinfo cr_techs " + std::string(r.techs));
  return out;
}

RemixSettings remix_told(std::span<const std::pair<std::string, std::string>> info) {
  RemixSettings s;
  for (const auto& [k, v] : info) {
    if (k == "cr_enabled") s.enabled = v == "1";
    if (k == "cr_items") s.items = v;
    if (k == "cr_items_look" && !v.empty()) s.items = v, s.items_drawn = true;
    if (k == "cr_player") s.player = v;
    if (k == "cr_physics") s.physics = v;
    if (k == "cr_player_collision") s.collision = v;
    if (k == "cr_sounds") s.sounds = v;
    if (k == "cr_monsters") s.monsters = v;
    if (k == "cr_monsters_match") s.monsters_match = v != "0";
    if (k == "cr_announcer") s.announcer = v;
    if (k == "cr_awards") s.awards = v;
    if (k == "cr_bots") s.bots = v;
    if (k == "cr_grapple") s.grapple = v;
    if (k == "cr_techs") s.techs = v;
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
               "first.";
}

std::string worn_line(const RemixFiles& r) {
  const std::string_view items = r.worn != nullptr    ? r.worn->items
                                 : r.looks != nullptr ? r.looks->items
                                 : r.arms != nullptr  ? r.arms->items
                                 : r.ours != nullptr  ? ge::classic::kOwnThings
                                                      : std::string_view();
  const auto whose = [](std::string_view id) {
    if (id == ge::classic::kOwnThings) return std::string("Shooter's Edge's");
    const ge::classic::content::Profile* other = ge::classic::content::find_profile(id);
    const std::string_view named = other != nullptr ? other->what : profiles::physics_game(id);
    return std::string(named.empty() ? id : named) + "'s";
  };
  std::string line = items.empty() ? "The weapons and armour are the game's own"
                                   : "The weapons and armour are " + whose(items);
  if (r.ours != nullptr && r.ours->drawn) line += " and hit as the game's own";
  line += r.figure == nullptr ? "; the players are the game's own"
                              : "; the players are " + whose(r.figure->player);
  line += r.physics == nullptr ? " and move as its own."
                               : " and move as " + whose(r.physics->physics) + ".";
  if (!r.heard.empty() && r.heard != r.played) line += " The sounds are " + whose(r.heard) + ".";
  if (r.monsters != r.played && profiles::lends_monsters(r.monsters) &&
      profiles::lends_monsters(r.played) &&
      (r.monsters != "rtcw" || server::lent_monsters(r.monsters) != nullptr))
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
                    std::span<const std::string> dirs, std::vector<ge::viewmodel::HeldModel>& out,
                    std::vector<std::string>* names) {
  // The set of `by` read, its names told.
  const auto load = [&](const GameAdapter& by, const SearchPath& from) {
    const bool at_eye = load_held_set(by, from, dirs, out);
    // Quake's ring turns the gun to glass (held_cloak.hpp), and a classic gun needs edges for it.
    if (at_eye && game.game->id == "q1") glass_edges_as_hands(out);
    if (names == nullptr) return at_eye;
    names->clear();
    if (at_eye) names->assign(by.game->held_weapons.begin(), by.game->held_weapons.end());
    return at_eye;
  };
  // A game library of Quake II's in the game's folder plays the match: Quake II's held set by
  // Quake II's names, read from the mod's folder over Quake II's packs (its own guns first).
  std::filesystem::path lib;
  if (const server::GameModule* m =
          remix.files.vfs.sources.empty() ? nullptr : server::folder_library(own.folder, lib))
    return load(adapter_of(m->id), remix.files);
  // Rules that name their weapons in code list their view models themselves, in weapon order: with
  // the other game's names for their own (`looks`), or its weapons on rows of their own (`arms`).
  std::vector<std::string_view> played;
  if (remix.worn == nullptr && (remix.looks != nullptr || remix.arms != nullptr))
    if (const ClientModule* m =
            client_module(remix.looks != nullptr ? remix.looks->played : remix.arms->played);
        m != nullptr && m->held_view_models != nullptr)
      m->held_view_models(played);
  if (remix.worn == nullptr && played.empty()) return load(game, own);
  profiles::GameProfile dressed = *game.game;
  dressed.pack_held_weapons = {};  // the worn game's weapons only: no mission pack's after them
  // The renamed rules' own view models, in their weapon order, by the names the players are told.
  std::vector<std::string_view> renamed;
  if (remix.worn != nullptr) {
    dressed.held_weapons = remix.worn->held;
  } else if (remix.looks != nullptr || remix.arms != nullptr) {
    const auto looks = remix.looks != nullptr ? remix.looks->looks : remix.arms->looks;
    for (const std::string_view model : played) {
      const profiles::Look* l = profiles::look_of(looks, model);
      renamed.push_back(l != nullptr ? l->to : model);
    }
    dressed.held_weapons = renamed;
  }
  GameAdapter wearing = game;
  wearing.game = &dressed;
  return load(wearing, remix.files);
}

}  // namespace shooters_edge::client
