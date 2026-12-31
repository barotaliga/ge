// CLASSIC REMIX: one classic game played with another's parts, a feature of classic-enhance
// (docs/goals/M18u.md). Off unless the player turns it on, and then only with two classic games
// loaded as FULL games (a shareware or demo install never counts), so a game loaded on its own
// keeps its own assets alone.
//
// - **The settings** (`RemixSettings`, `bind_remix`): `cr_enabled` (0 off, the default; 1 on)
//   and `cr_items` (empty: the played game's own items; a game's id its: q1 Quake's,
//   q2 Quake II's), both kept in the player's config. They are SERVER settings (`kServer`,
//   `kServerInfo`): the window's own match plays them and tells them in its server info, and our
//   client joining a match plays the one its server tells (`remix_told`, below).
// - **The check** (`remix_check`): the installs the window knows, each with its edition; the
//   remix is on when it is enabled and a second full game is there, else the refusal says what
//   is missing in the game's words.
// - **Another game's map** (`map_game`, `remix_entities`): a map found only in the other game's
//   packs is played in the played game, its items made the played game's (or `cr_items`'s) by
//   the remix table (profiles/remix.hpp).
// - **Another game's items** (`items_game`): with `cr_items` naming the other game, a game's own
//   maps are played with that game's items, and the HUD that shows them is that game's. The
//   played game's rules keep their numbers and wear the other game's things (`worn_arsenal`):
//   its weapons in the hand and on the floor, their missiles and sounds, its armour. Rules that
//   name their things in code (Quake II's) wear the other game's by name instead
//   (`worn_looks`): the server's `sv_wear` renames each model and sound as the players are told it.
// - **The players** (`worn_figure`, `worn_physics`): `cr_player` draws every player as that game's
//   figure, read from the remix's files; `cr_physics` gives the played game's move that game's
//   running speed, friction and air by server lines (profiles/remix_arsenal.hpp).
// - **Over a mod** (`cr_over_mods`): a mod's own rules set their weapons and physics, so the remix
//   leaves them be; with `cr_over_mods 1` the physics `cr_physics` names are set over the mod's
//   (`wear_lines`). What a mod's weapons do is its own code: they are never swapped.
// - **The monsters** (`remix_monsters`): `cr_monsters` names the game whose monsters a map's are
//   made (profiles/remix_monsters.hpp), whole, where the played game's rules run them; with it 0
//   the played game's, so another game's map plays with the played game's monsters.
// - **The sounds** (`heard_game`): `cr_sounds` names the game every multiplayer sound is heard as
//   (profiles/remix_sounds.hpp), on the client, whoever's things the rules wear: with it 0 the
//   played game's, so `cr_items` alone swaps what is seen and never what is heard.
// - **The menu and the letters** (client/remix/remix_pictures.hpp): `cr_menu` names the game whose
// menu
//   pictures are drawn and whose glyph sheet writes every letter; `se` draws Shooter's Edge's own
//   menus (menu/game_menu.hpp), with the remix off too. It is the player's own setting:
//   the menu is drawn before any server is joined. Every other cr_ setting is the server's (below),
//   but for the crosshair, the blood on the view and the hit beep (`cr_crosshair`, `cr_hurt`,
//   `cr_hitsound`, client/remix/remix_hurt.hpp), which are the player's own too.
//
// ge:summary Classic remix: cr_enabled and cr_items, the two-full-games check, items swapped
// ge:keywords remix classic-remix cr_enabled cr_items remix_check remix_entities items_game
// ge:keywords cr_player cr_physics worn_figure worn_physics cr_sounds heard_game cr_over_mods
// ge:keywords cr_monsters remix_monsters cr_menu letters server-remix remix_told remix_info_lines
// ge:keywords other-game-map item-swap full-game entity-text map-items cr_hurt cr_hitsound
// ge:skill shooter enhance
// ge:test tests/shooters_edge_remix_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bsp/map.hpp"
#include "console/cvar.hpp"
#include "shooter/body_boxes.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/profiles/own_remix.hpp"
#include "shooters_edge/profiles/remix.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "viewmodel/held.hpp"

namespace ge::quakec {
struct Progs;
}

namespace shooters_edge::client {

struct GameAdapter;
struct ListenOptions;
struct GameContent;
struct LoadedMap;

struct RemixSettings {
  bool enabled = false;      // cr_enabled
  std::string items;         // cr_items: "" the played game's; a game's id (q1, q2) that game's; se
                             // Shooter's Edge's own
  bool items_drawn = false;  // a server says (`cr_items_look`): `items` are what is seen and heard
                             // alone, its rules a mission pack's own
  std::string player;        // cr_player: the same for the players' figure
  std::string physics;       // cr_physics: the same for the players' bodies' physics
  std::string collision;     // cr_player_collision: the same for the players' boxes
  std::string sounds;        // cr_sounds: the same for the sounds heard
  bool over_mods = false;    // cr_over_mods: the swaps above set over a mod's own too
  std::string monsters;      // cr_monsters: the same for a campaign map's monsters
  bool monsters_match = true;  // cr_monsters_match: as hard as those they replace
  std::string menu;            // cr_menu: the same for the menu's pictures and its letters; se
                               // Shooter's Edge's own menus, the menu's own business (`other_menu`)
  std::string crosshair;       // cr_crosshair: the same for the crosshair's marks
  std::string announcer;       // cr_announcer: "" the played game's, q3 Quake III Arena's voice
  std::string awards;          // cr_awards: "" the played game's, q3 Quake III Arena's awards
  std::string bots;      // cr_bots: "" the played game's own bots, q3 Quake III Arena's as guests
  std::string hurt;      // cr_hurt: "" the played game's, q3 Quake III Arena's blood on the view
  std::string hitsound;  // cr_hitsound: "" the played game's, q3 Quake III Arena's hit beep
  std::string grapple;   // cr_grapple: "" the played game's own, q2 Quake II's grapple
  std::string techs;     // cr_techs: "" the played game's own, q2 Quake II's four techs
  profiles::RemixBalance
      balance;             // cr_items_strong_min, cr_items_strong_share, cr_items_pool_radius
  bool expansions = true;  // cr_expansions: the mission packs' maps and items taken too
  bool operator==(const RemixSettings&) const = default;
};

// The game whose menu the remix draws: `cr_menu`'s, but "" for `se`. Shooter's Edge's own menus
// need no other game's files, so the menu reads that itself (`GameMenu::ours`), remix on or off.
inline std::string other_menu(const RemixSettings& s) {
  return s.menu == ge::classic::kOwnThings ? std::string() : s.menu;
}

// The parts the remix swaps, as the window compares them: cr_items, cr_player, cr_physics,
// cr_sounds, cr_over_mods, cr_monsters, cr_menu, cr_crosshair, cr_announcer, cr_awards, cr_bots,
// cr_player_collision, cr_hurt, cr_hitsound, cr_grapple, cr_techs.
using RemixParts = std::array<std::string, 16>;
inline RemixParts remix_parts(const RemixSettings& s) {
  return {s.items,    s.player,      s.physics,   s.sounds,    s.over_mods ? "1" : "0",
          s.monsters, other_menu(s), s.crosshair, s.announcer, s.awards,
          s.bots,     s.collision,   s.hurt,      s.hitsound,  s.grapple,
          s.techs};
}

// Whether `s` asks for a part that is the player's screen alone, whatever level is on it: the menu,
// the crosshair, the blood on the view, the hit beep.
inline bool asks_screen(const RemixSettings& s) {
  return !other_menu(s).empty() || !s.crosshair.empty() || !s.hurt.empty() || !s.hitsound.empty();
}

// While a map is played only the parts that need no map started apply at once, the rest waiting
// for the next map (`live_remix`, client/remix/remix_live.hpp): the HUD and the held weapons switch
// when the map's items do, not before. With no map in play (the title), or a map asked for this
// frame, every change is taken.
inline bool remix_waits(bool map_in_play, bool map_asked) { return map_in_play && !map_asked; }

// `cr_enabled`, `cr_items`, `cr_player`, `cr_player_collision`, `cr_physics`, `cr_sounds`,
// `cr_announcer`, `cr_awards`, `cr_over_mods`, `cr_monsters`, `cr_monsters_match`,
// `cr_menu`, `cr_crosshair`, `cr_hurt`, `cr_hitsound`, `cr_grapple`, `cr_techs`, `cr_expansions`
// and the balance's, writing `out`.
void bind_remix(ge::console::Cvars& cvars, RemixSettings* out);

// A classic game the window knows: its content profile id, its install and its edition.
struct KnownGame {
  std::string id;
  std::string basedir;
  Edition edition = Edition::unknown;
};

struct RemixState {
  bool on = false;
  std::string other;            // the other full game's profile id ("" when off)
  std::string other_basedir;    // its install
  std::vector<KnownGame> more;  // the full games past it, their maps playable too
  bool expansions = true;       // cr_expansions: the other game's mission packs mounted too
  // Quake II's install while `cr_grapple` or `cr_techs` asks for its things and it holds them (its
  // capture the flag's folder, `kFlagFolder`), else "": their models and sounds are read there.
  std::string flag_basedir;
  std::string why;  // when off but enabled: what is missing, in the game's words
};

// Whether the settings ask for our own things (`cr_items se`, profiles/own_remix.hpp), which needs
// no second game and no other game's files.
inline bool asks_ours(const RemixSettings& s) {
  return s.enabled && s.items == ge::classic::kOwnThings;
}
// Whether they ask for anything of another game's by name.
bool asks_others(const RemixSettings& s);
// Whether they ask for the grapple or the techs, which are Quake II's capture the flag's and played
// in Quake II's other matches too.
inline bool asks_flag_things(const RemixSettings& s) {
  return s.enabled && (!s.grapple.empty() || !s.techs.empty());
}
// Quake II's capture the flag as it is installed: a folder beside its base game's.
inline constexpr std::string_view kFlagFolder = "ctf";
// Quake II's install among those the window or the server knows, as `RemixState::flag_basedir`;
// `why` says what is missing when the things are asked for and it holds none.
std::string flag_install(const RemixSettings& s, std::span<const KnownGame> games,
                         std::string& why);

// The classic games this computer knows: the played one at `played_basedir`, the others from
// their `fs_basedir_<id>` in `base` (installs.hpp), each with its edition; a game whose matches
// are its own server's (Quake III Arena) too, though only a game the remix mounts is the other
// game (`remix_check`).
std::vector<KnownGame> known_games(const BaseGame& base, std::string_view played,
                                   const std::string& played_basedir);

// Whether the remix is on while `played` is played, from the games the window knows.
RemixState remix_check(const RemixSettings& s, std::string_view played,
                       std::span<const KnownGame> games);

// The profile id of the game whose items a map gets while the remix is on: `cr_items`'s game
// when it names a content profile, else `played`'s.
std::string_view items_game(const RemixSettings& s, std::string_view played);

// What a rewrite did, for the console and the lab.
struct RemixSwap {
  std::string from, to;  // class names; `to` empty: dropped
  int count = 0;
};
struct RemixReport {
  std::vector<RemixSwap> swaps;    // in the order first met
  int items = 0;                   // items met
  int swapped = 0;                 // items given another class name
  int dropped = 0;                 // items left out (no match, or a pool too small)
  int weapons = 0;                 // weapons laid down
  int strong_by_role = 0;          // strong weapons the role table alone gave
  int strong = 0;                  // strong weapons after the balance
  int pooled = 0;                  // small pickups added into pools
  int laid = 0;                    // the pools' pickups laid down again, stacked ones too
  int pool_dropped = 0;            // pool pickups whose spot was left empty
  int pool_total = 0;              // what the pools held (health and armour points)
  int pool_laid = 0;               // what was laid down for them
  int to_ammo = 0;                 // weak weapons past `weak_same` laid down as their ammo
  int matched = 0;                 // monsters made as hard as those they replace
  int undrawn = 0;                 // monsters left the game's own: the other's figure is missing
  std::vector<std::string> notes;  // each balance step, for the lab and the console's log
};

// The entity text `text` of a map whose items are `from`'s, with every item made `to`'s by the
// remix table and the map then balanced (profiles/remix.hpp: the weapons' tiers, the pools), into
// `out`. The same text when the games are the same. False with `error` when the text does not
// parse.
// `packs` (`cr_expansions`): whether a mission pack's items are read, and the played pack whose own
// weapons are laid down where it has them (profiles/remix.hpp's `kPackSpawns`).
bool remix_entities(std::string_view text, std::string_view from, std::string_view to,
                    std::string& out, RemixReport* report, std::string& error,
                    const profiles::RemixBalance& balance = {},
                    const profiles::RemixPacks& packs = {});

// The line the console prints for a rewrite, in the game's words.
std::string remix_line(const RemixReport& r, std::string_view to);

// THE OTHER GAMES' FILES while the remix is on: the search path of the other game, opened from its
// install, over those of every further full game (`RemixState::more`), with the played game's own
// mounted over them all, so another game's map reads its own wall textures and sky while every
// model, sound and picture the played game's rules name is the played game's.
// The window keeps one and opens it again when the settings or the game change (`open_remix`).
struct RemixFiles {
  RemixState state;
  std::string played;        // the played game's profile id
  SearchPath files;          // the other games', the played game's over them (empty while off)
  size_t other_sources = 0;  // how many of `files`' first sources are the other games'
  profiles::RemixBalance balance;  // the settings' (the window copies them before a load)
  // The played game's mission pack folder, lower case ("" the base game, or `cr_expansions 0`
  // while another game is mixed in).
  std::string pack;
  // The other game's weapons and armour the played game's rules wear (`cr_items`,
  // profiles/remix_arsenal.hpp), or null: its models and sounds are read from `files`.
  const profiles::RemixArsenal* worn = nullptr;
  // The other game's things the played game's rules wear by name (`sv_wear`), or null.
  const profiles::RemixLooks* looks = nullptr;
  // The other game's weapons the played game's own rules fire with nothing renamed (`sv_wear`),
  // or null.
  const profiles::RemixArms* arms = nullptr;
  // Our own weapons, ammunition, armour and health on the played game's rules (`cr_items se`; in
  // the picture alone over a mission pack's own program, `OwnRemix::drawn`), or null: under the
  // game's own names, so nothing is read from `files`, and whether or not another game is there
  // (`state.on`).
  const profiles::OwnRemix* ours = nullptr;
  // The figure every player is drawn as (`cr_player`), or null: each their own.
  const profiles::RemixFigure* figure = nullptr;
  // How the players move (`cr_physics`): the server lines that set the other game's, or null.
  const profiles::RemixPhysics* physics = nullptr;
  // The game whose boxes the players stand, crouch and lie dead in (`cr_player_collision`, the
  // server line `sv_body`): "" while off or the played game's own.
  std::string_view body;
  // The game every sound is heard as (`cr_sounds`, `heard_game`): "" while off.
  std::string_view heard;
  // The worn things are taken with their own game's sounds (`cr_sounds` names no other).
  bool things_heard = false;
  // The game whose monsters a map is played with (`cr_monsters`, `heard_game`'s rule): "" while
  // off.
  std::string_view monsters;
  bool monsters_match = true;  // `cr_monsters_match`
  // The games whose menu pictures and glyph sheet (both `cr_menu`'s) the window draws
  // (client/remix/remix_pictures.hpp, `heard_game`'s rule): "" while off.
  std::string_view menu, charset;
  // The game whose crosshair marks the window draws in the played game's place (`cr_crosshair`,
  // client/remix/remix_pictures.hpp, `heard_game`'s rule): "" while off.
  std::string_view crosshair;
  // The game whose announcer speaks (`cr_announcer`, `voice_game`) and whose awards a match gives
  // (`cr_awards`): "" while off or the played game's own.
  std::string_view voice, awards;
  // The game whose own bots join a match as guests (`cr_bots`, `voice_game`'s rule): "" while off
  // or the played game's own bots play.
  std::string_view bots;
  // The game whose blood splashes on the view when the player is hurt (`cr_hurt`) and whose beep
  // he hears when his shot hurts someone (`cr_hitsound`), both `voice_game`'s rule
  // (client/remix/remix_hurt.hpp): "" while off or the played game's own.
  std::string_view hurt, hitsound;
  // The game whose grapple the players have (`cr_grapple`) and whose techs lie on the map
  // (`cr_techs`), the server lines `sv_grapple` and `sv_techs`: "" the played game's own rules.
  std::string_view grapple, techs;
  // A mod's own module plays the rules (its qwprogs.qvm), or a mission pack's own program plays
  // its campaign (`rules_keep_own`): it sets the weapons, the HUD's numbers and the physics, so
  // `cr_items` and `cr_physics` take nothing; the maps and figures still swap.
  bool mod_rules = false;
  // True while the rules or the players wear the other game's things: read from `files`.
  bool wearing() const {
    return worn != nullptr || looks != nullptr || arms != nullptr || figure != nullptr;
  }
  // True while the weapons held are not the game's own (cr_items, or another game's rules).
  bool wears_items() const { return worn != nullptr || looks != nullptr || arms != nullptr; }
  // True while the server reads the other game's files: wearing, the grapple or the techs, or
  // `cr_monsters` naming the other game (its monsters' models and sounds).
  bool from_files() const {
    return wearing() || flag_things() || (!monsters.empty() && monsters != played);
  }
  // True while the grapple or the techs are Quake II's capture the flag's.
  bool flag_things() const { return !grapple.empty() || !techs.empty(); }
  // Where a level's world and its models are read: the remix's `files` for another game's map
  // (`theirs`) or while the server names models of another game's, else the game's `own`.
  const SearchPath& level_from(const SearchPath& own, bool theirs) const {
    return state.on && (theirs || from_files()) ? files : own;
  }
  // True while a sound may be heard from the other game's files: wearing, or `cr_sounds` naming it.
  bool heard_from_files() const {
    return wearing() || flag_things() || (!heard.empty() && heard != played);
  }
  // How many of the first sources the game heard owns (DemoSounds::hear_as's `theirs`): the other
  // game's while the sounds are its, else 0.
  size_t heard_theirs() const {
    return !heard.empty() && heard != played && heard == state.other ? other_sources : 0;
  }
  // How many of the first sources the worn things' game owns, for the sounds of taking them and of
  // their coming back (DemoSounds::hear_as's `things`); 0: they are heard as every other sound.
  size_t heard_things() const { return things_heard ? other_sources : 0; }
  // Where the sounds are read: the remix's `files` while `heard_from_files`, else the game's `own`.
  const SearchPath& heard_from(const SearchPath& own) const {
    return heard_from_files() ? files : own;
  }
  void undress() {
    worn = nullptr, looks = nullptr, ours = nullptr, figure = nullptr, physics = nullptr,
    heard = {}, things_heard = false, body = {};
    menu = {}, charset = {}, voice = {}, awards = {}, hurt = {}, hitsound = {};
    grapple = {}, techs = {};
  }
  // True while a base game's campaign needs the engine's own campaign rules: they wear the other
  // game's weapons, or ours, by the arsenal's rows (`cr_items`) and run its monsters
  // (`cr_monsters`), where the packs' own program fires its own weapons and has no spawn for the
  // other game's monsters (a map of them would stand empty). A mod's rules and a mission pack's
  // program keep their own.
  bool wants_own_campaign() const {
    const bool others = worn != nullptr || (!monsters.empty() && monsters != played);
    return !mod_rules && pack.empty() && (ours != nullptr || (state.on && others));
  }
};

// The program a campaign's next map runs: `own` (the engine's own campaign rules) while `r`
// `wants_own_campaign` and they are there, else `pack` (the packs' program NEW GAME runs).
inline const ge::quakec::Progs* remix_campaign(const RemixFiles* r, const ge::quakec::Progs* pack,
                                               const ge::quakec::Progs* own) {
  return r != nullptr && own != nullptr && pack != nullptr && r->wants_own_campaign() ? own : pack;
}

// What the played game's rules wear while `r` is on (`worn_arsenal`, `worn_looks`) and the
// players' figure (`worn_figure`) and physics (`worn_physics`) set in `r`; true when it changed. A
// setting that names a game whose files are not among `r.state`'s takes nothing
// (`remix_there`, client/remix/remix_borrowed.hpp).
bool remix_dress(RemixFiles& r, const RemixSettings& s, std::string_view played);

// Whether the rules the next map plays keep their own weapons and armour (RemixFiles::mod_rules):
// a mod's module or game library (`content`), or a mission pack's own program, which runs the
// campaign while the remix takes the pack in (`RemixFiles::pack`: `wants_own_campaign` is false)
// and no match's rules are set in `next` (`deathmatch`). A match over a pack is the engine's own
// rules, which wear the other game's things.
bool rules_keep_own(const GameContent& content, const RemixFiles& r, const ListenOptions& next);

// The server's lines while `r` wears the other game's things: the worn arsenal's, or the game's
// `own` with `sv_wear` naming the game worn; then the lines of the physics taken (`cr_physics`)
// and `sv_body` naming the boxes (`cr_player_collision`).
std::vector<std::string> worn_lines(const RemixFiles& r, const std::vector<std::string>& own);

// The settings a game whose matches are its own server's (Quake III Arena) takes `r`'s parts by
// for a map, as name and value: `sv_wear` (the weapons worn, `cr_items`), `sv_physics`
// (`cr_physics`, taken during a map too: `own_server_changes`, client/remix/remix_live.hpp) and
// `sv_body`
// (`cr_player_collision`), each "" while off or the game's own, so a server still running goes back
// to its own when the remix is turned off; then `cr_enabled`, `cr_expansions` and, while on, each
// other full game's install (`fs_basedir_<id>`), whose maps the server plays when its own files
// hold no map by the name.
std::vector<std::pair<std::string, std::string>> own_server_remix(const RemixFiles& r);
// The same from the player's settings as they stand now (`s`) and the `games` this computer knows
// (`known_games`), nothing opened: a map asked for inside such a match goes straight to the
// running server, so what the window last opened may be older than the settings. `mod_rules` is
// RemixFiles::mod_rules.
std::vector<std::pair<std::string, std::string>> own_server_remix(const RemixSettings& s,
                                                                  std::string_view played,
                                                                  std::span<const KnownGame> games,
                                                                  bool mod_rules);

// What the window's match tells everyone who joins (`remix_info_lines`) and whose bots play its
// bots as guests (`cr_bots`), with that game's install among `base`'s for `played` at `basedir`.
void tell_remix(ListenOptions& opt, const RemixFiles& r, const BaseGame& base,
                std::string_view played, const std::string& basedir);

// The window's server lines while `r` is dressed: `opt.arsenal` (`worn_lines`) and, while a mod's
// own rules play and `cr_over_mods` is on, `opt.over_mod`: the physics taken (`cr_physics`) and
// the boxes (`cr_player_collision`).
void wear_lines(ListenOptions& opt, const RemixFiles& r, const std::vector<std::string>& own);

// THE SERVER'S REMIX (M18u13c): the cr_ settings are the server's. A match the window hosts tells
// every client the remix it plays in its server info (`remix_info_lines`: `cr_enabled 1` and each
// part that names another game: `cr_items`, `cr_player`, `cr_player_collision`, `cr_physics`,
// `cr_sounds`, `cr_monsters`, `cr_announcer`, `cr_awards`); our client, joining it or playing a
// demo of it, reads them back (`remix_told`) and plays the level as the server does: the other
// game's files opened, its map, figures and sounds read from them, whatever the player's own cr_
// settings say. A server that tells none is played as itself.
std::vector<std::string> remix_info_lines(const RemixFiles& r);
// The remix a server's info tells (`key`, `value` pairs as a demo's state keeps them): off when it
// names none.
RemixSettings remix_told(std::span<const std::pair<std::string, std::string>> info);
// The window's choice between the two: while a server joined or a demo plays (`follow` at each
// of its levels and when its info changes), the remix its server tells (a change during a level
// too), with the player's own screen (`asks_screen`: his alone, no server tells them, and worn
// where the server tells no remix too); else (`on` false) the player's own settings.
struct ServerRemix {
  mutable RemixSettings told;  // `of` sets the player's own parts in it
  bool on = false;
  bool serves = false;  // the server itself plays remixed: its level is read from the other games
  std::vector<std::pair<std::string, std::string>> info;  // what `told` was read from
  void follow(const std::vector<std::pair<std::string, std::string>>& now) {
    told = remix_told(now);
    serves = told.enabled;
    info = now;
    on = true;
  }
  const RemixSettings& of(const RemixSettings& own) const {
    if (!on) return own;
    told.menu = own.menu, told.crosshair = own.crosshair;
    told.hurt = own.hurt, told.hitsound = own.hitsound;
    told.enabled = serves || (own.enabled && asks_screen(own));
    return told;
  }
  // Whether the level played is read with the other games' files, the remix being `open`.
  bool level_remixed(bool open) const { return open && (!on || serves); }
};

// The entity text `text` of a map played on `played`'s rules with every monster made game `to`'s
// by the monster table (profiles/remix_monsters.hpp), where `played`'s rules run it, else the
// played game's own partner, into `out`; each change counted in `report`'s swaps. Unchanged for a
// game that dresses its own people itself (`sv_monsters`). False with `error` when the text does
// not parse. `files` (the remix's): a monster of a game's module whose figure they do not hold is
// not put there, since nobody would see it (`RemixReport::undrawn`); null: none is looked for.
// `match`
// (`cr_monsters_match`): another game's monster is told the health and the harm of the played
// game's it stands for (classic/monster_might.hpp's keys).
bool remix_monsters(std::string_view text, std::string_view played, std::string_view to,
                    std::string& out, RemixReport* report, std::string& error,
                    const SearchPath* files = nullptr, bool match = false);

// The console's line when a cr_ setting changes while classic remix is off: `why` it is off though
// cr_enabled is on (open_remix_for's answer), or "" when cr_enabled is off.
std::string remix_off_line(const std::string& why);

// The console's line when what the rules wear changes to `r`'s, in the game's words.
std::string worn_line(const RemixFiles& r);

// `worn_line` when it differs from the line last `said` (the game's own before any), and `said`
// set to it; "" when nothing the players see changed (the window's first open of its files).
std::string worn_news(const RemixFiles& r, std::string& said);

// The held weapons the window draws while `remix` wears the other game's things: their view
// models through the remix's files, else the game's own from `own` (held.hpp's `load_held_set`).
// True when they are authored at the eye. `names`: each one's model by its place, the played
// game's own where nothing is worn (empty: our own set).
bool load_worn_held(const GameAdapter& game, const RemixFiles& remix, const SearchPath& own,
                    std::span<const std::string> dirs, std::vector<ge::viewmodel::HeldModel>& out,
                    std::vector<std::string>* names = nullptr);

// The arsenal `played`'s rules wear with what `items`'s own module lends (`GameModule::
// lends_things`, in the places of profiles/lent_remix.hpp), made at the first ask and kept; null
// when the build has no such module, or `played` no places for its things.
const profiles::RemixArsenal* lent_arsenal(std::string_view played, std::string_view items);

// The arsenal the played game's rules wear while `state` is on: `cr_items`'s game's things on the
// played game's numbers, or null (off, the played game's own, or no row for the pair).
// Where the tables have no row for it, a game's module may lend its own (`lent_arsenal`).
const profiles::RemixArsenal* worn_arsenal(const RemixSettings& s, const RemixState& state,
                                           std::string_view played);

// The renames the played game's rules wear while `state` is on (`cr_items`'s game's things by
// name), or null: the rules that name their things in code (profiles/remix_arsenal.hpp's
// `kRemixLooks`).
const profiles::RemixLooks* worn_looks(const RemixSettings& s, const RemixState& state,
                                       std::string_view played);

// The figure every player is drawn as while `state` is on: `cr_player`'s game's, or null (off,
// the played game's own, or no row for the pair).
const profiles::RemixFigure* worn_figure(const RemixSettings& s, const RemixState& state,
                                         std::string_view played);

// The game whose boxes the players take while `state` is on: `cr_player_collision`'s id, or ""
// (off, the played game's own, a mod's own rules, or no such game).
std::string_view worn_body(const RemixSettings& s, const RemixState& state, std::string_view played,
                           bool mod_rules);

// The physics the players take while `state` is on: `cr_physics`'s game's, or null (off, the played
// game's own, or no row for the pair).
const profiles::RemixPhysics* worn_physics(const RemixSettings& s, const RemixState& state,
                                           std::string_view played);

// The game every sound is heard as while `state` is on: `cr_sounds`'s game, else the played
// game's own (so the other game's weapons worn by `cr_items` fire with the played game's shots);
// "" while off, each sound heard as the server names it.
std::string_view heard_game(const RemixSettings& s, const RemixState& state,
                            std::string_view played);

// The game a voice setting (`cr_announcer`, `cr_awards`: `asked`) names while `state` is on and
// another game is played: "q3" for Quake III Arena's, the one game with an announcer and awards
// (and the one whose bots join another game's match, `cr_bots`);
// "" while off, for any other word, and while Quake III Arena is itself played.
std::string_view voice_game(std::string_view asked, const RemixState& state,
                            std::string_view played);

// The files of the other game `game` alone, from its own install: for what two games keep under one
// name (a crosshair, a menu's letters), which `RemixFiles::files` answers with the played game's.
// False when the remix is off or mounts no such game.
bool lone_game_files(const RemixFiles& r, std::string_view game, SearchPath& out);

// Opens the other game's files for `state` under the played game's install `basedir` (its game
// folder `game`); closes them when it is off. False with the reason in the game's words when an
// install does not open. `multiplayer`: the played game's packs are its multiplayer program's
// (load_order.hpp's `two_programs`).
bool open_remix(RemixFiles& r, const RemixState& state, std::string_view played,
                const std::string& basedir, const std::string& game, std::string& error,
                bool multiplayer = false);

// The console's line for a remix opened: whose maps can be played too.
std::string remix_on_line(const RemixState& state);

// The remix `s` asks for checked against the games the window knows (`base`, installs.hpp) and
// opened into `r` (`remix_check`, `open_remix`); the console's line about it, "" when none.
std::string open_remix_for(RemixFiles& r, const RemixSettings& s, const BaseGame& base,
                           std::string_view played, const std::string& basedir,
                           const std::string& game, bool multiplayer = false);

// The file of the map `name` out of the first of the `others` that holds one, its base game before
// its mission packs (`expansions`, `cr_expansions`), into `bytes`; false when none does. Nothing
// stays open: for a server that plays another game's map now and then (Quake III Arena's own,
// games/q3/net/q3_dedicated.hpp), where a window keeps `RemixFiles` open.
// `script`, when given, is the map's own script beside it ("" when it has none).
bool find_other_map(std::span<const KnownGame> others, bool expansions, const std::string& name,
                    std::vector<uint8_t>& bytes, std::string* script = nullptr);

// The game whose map `map` is, by its family and version: "q1", "q2", "q3" or "rtcw".
std::string_view game_of_map(const ge::bsp::Map& map);

// The map `name`: the played game's own from `files`, else (the remix on) another game's from
// `remix->files`, its items made the played game's (`said`: the line saying so). A map of brushes
// Quake plays is played on its programs' rules, traced through its brushes; a map of clip hulls
// another game plays is given brushes (bsp/cells.hpp). Quake III Arena's own server makes the
// entities its own (games/q3/server/q3_map_level.hpp), and so does Return to Castle Wolfenstein's,
// so a map for either keeps its text here.
std::unique_ptr<LoadedMap> load_remixed_map(const SearchPath& files, const std::string& name,
                                            const RemixFiles* remix, std::string& error,
                                            std::string* said = nullptr);

}  // namespace shooters_edge::client
