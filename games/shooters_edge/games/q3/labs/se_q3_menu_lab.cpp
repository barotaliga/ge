// The se-q3-menu lab: Quake III Arena's menu in its own look (games/q3/menu/q3_look.hpp), one
// picture a page: the root under its flaming banner (with SELECT GAME and as the game built alone
// has it), a page of doors between the frames, the page ESCAPE opens in an arena, and pages of
// settings in the small letters with a switch, a choice and a slider focused in turn; and the
// screen after a single-player arena (q3_postgame.hpp) at the stand, an award shown and its
// buttons.
//
// With `--pack` the letters, frames, emblem and banner are the player's own. With none the look is
// drawn from its stand-in sheets (plain blocks for letters), so the layout reads with nothing
// loaded: that is what the smoke run digests. `--t` is the moment drawn (the banner's flames and
// sway, the focused row's pulse).
//
// ge:summary The se-q3-menu lab: Quake III Arena's menu pages drawn in the game's own look
// ge:keywords lab se-q3-menu q3 menu own-look root banner flames doors frames arena-page settings
// ge:keywords small-letters switch slider pk3 fixture server-browser arena-servers postgame
// ge:skill labs ui
// ge:test tests/shooters_edge_q3_look_test.cpp
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <string>
#include <vector>

#include "lab/lab.hpp"
#include "net/sim_network.hpp"
#include "net/transport.hpp"
#include "replay/recordings_page.hpp"
#include "shooters_edge/games/q3/hud/q3_roster.hpp"
#include "shooters_edge/games/q3/menu/q3_bot_names.hpp"
#include "shooters_edge/games/q3/menu/q3_credits.hpp"
#include "shooters_edge/games/q3/menu/q3_error_box.hpp"
#include "shooters_edge/games/q3/menu/q3_figures.hpp"
#include "shooters_edge/games/q3/menu/q3_look.hpp"
#include "shooters_edge/games/q3/menu/q3_model_page.hpp"
#include "shooters_edge/games/q3/menu/q3_pages.hpp"
#include "shooters_edge/games/q3/menu/q3_postgame.hpp"
#include "shooters_edge/menu/config_pages.hpp"
#include "shooters_edge/menu/games_page.hpp"
#include "shooters_edge/menu/player_view.hpp"
#include "shooters_edge/menu/servers_page.hpp"
#include "ui/raster.hpp"
#include "vfs/search.hpp"

namespace {

namespace gl = ge::lab;
namespace sm = shooters_edge::menu;
namespace ui = ge::ui;

// A server of the lab's own on the simulated network: asked with one byte, it answers with a
// line of its name, map, players, places and game.
size_t lab_status(uint8_t* out, size_t cap) {
  if (cap < 1) return 0;
  out[0] = '?';
  return 1;
}
bool lab_reply(const uint8_t* data, size_t size, ge::net::ServerInfo& out) {
  if (size < 2 || data[0] != '!') return false;
  out = {};
  std::vector<std::string> words(1);
  for (size_t i = 1; i < size; ++i) {
    if (data[i] == '|')
      words.emplace_back();
    else
      words.back() += static_cast<char>(data[i]);
  }
  if (words.size() < 5) return false;
  out.name = words[0];
  out.map = words[1];
  out.players = std::atoi(words[2].c_str());
  out.max_players = std::atoi(words[3].c_str());
  // Then the game type's number or a mod's name, and `name:score:ping` for each player.
  if (!words[4].empty() && words[4][0] >= '0' && words[4][0] <= '9')
    out.keys.emplace_back("g_gametype", words[4]);
  else
    out.game = words[4];
  for (size_t i = 5; i < words.size(); ++i) {
    const size_t a = words[i].find(':'), b = words[i].rfind(':');
    ge::net::ServerPlayer& p = out.roster.emplace_back();
    p.name = words[i].substr(0, a);
    p.frags = std::atoi(words[i].c_str() + a + 1);
    p.ping_ms = std::atoi(words[i].c_str() + b + 1);
  }
  return true;
}

bool read_whole(const std::string& path, std::vector<uint8_t>& out) {
  std::FILE* f = std::fopen(path.c_str(), "rb");
  if (f == nullptr) return false;
  uint8_t chunk[65536];
  for (size_t n; (n = std::fread(chunk, 1, sizeof chunk, f)) > 0;)
    out.insert(out.end(), chunk, chunk + n);
  std::fclose(f);
  return true;
}

// One picture: the pages opened in turn from the root, the row focused, and whether an arena
// shows behind.
struct Scene {
  const char* id;
  std::vector<const char*> pages;
  const char* focus;
  bool arena;
  bool alone;  // the game built alone: no SELECT GAME on the root
  const char* title;
  const char* caption;
  const char* look_for;
};

const Scene kScenes[] = {
    {"root",
     {},
     "single",
     false,
     false,
     "THE ROOT",
     "The emblem behind, the flaming banner across the top, the rows in red capitals from row 134.",
     "SINGLE PLAYER glows; the other rows are darker red; the rights line runs along the bottom."},
    {"root-alone",
     {},
     "multi",
     false,
     true,
     "THE ROOT OF THE GAME BUILT ALONE",
     "With no other game to pick, the root is the game's own seven rows from row 134.",
     "Row for row where the game's own menu has them; MULTIPLAYER glows."},
    {"setup",
     {"options"},
     "player",
     false,
     false,
     "SETUP, A PAGE OF DOORS",
     "The column between the packs' two frames under the title in the banner capitals.",
     "PLAYER glows; the way back is the picture in the lower left corner."},
    {"arena",
     {"game"},
     "start",
     true,
     false,
     "THE PAGE ESCAPE OPENS IN AN ARENA",
     "The arena left showing (here a grey ground), the round frame, the rows at three quarters.",
     "The rows stand inside the frame; nothing else is drawn over the arena."},
    {"options",
     {"options", "prefs"},
     "cg_marks",
     false,
     false,
     "GAME OPTIONS, A SWITCH FOCUSED",
     "Rows of the small letters: the label left of the middle, the value right of it.",
     "The focused row is yellow on an orange bar with the arrow; switches show their lamps."},
    {"sound",
     {"options", "video", "sound"},
     "volume",
     false,
     false,
     "SYSTEM SETUP'S SOUND, A SLIDER FOCUSED",
     "A slider is the packs' track and knob, its number after it; the set's tabs at the left.",
     "The knob stands on the track; GRAPHICS, DISPLAY, SOUND and NETWORK down the left."},
    {"graphics",
     {"options", "video"},
     "tab:video",
     false,
     false,
     "SYSTEM SETUP'S GRAPHICS",
     "The game's video mode, texture detail and filter ahead of the shared picture rows, the "
     "set's tabs at the left in the big capitals.",
     "GRAPHICS, the page's own tab, glows; the rows stand right of the tabs."},
    {"controls",
     {"options", "input", "controls"},
     "c3",
     false,
     false,
     "CONTROLS: LOOK",
     "The game's four tabs at the left, LOOK open first: looking up and down, mouse look, center "
     "view, zoom; DEFAULTS under them, the column about the middle; the worn figure at the right "
     "and the player's name along the bottom.",
     "CENTER VIEW is focused; each row's keys stand in the value column; the four tabs dim; "
     "UNNAMEDPLAYER under the hint."},
    {"controls_shoot",
     {"options", "input", "controls_shoot"},
     "c18",
     false,
     false,
     "CONTROLS: SHOOT",
     "SHOOT's tab: attack, the weapons stepped through, then a row for each weapon by number.",
     "GAUNTLET is focused and reads 1; the weapons' keys by number."},
    {"keydefaults",
     {"options", "input", "controls", "keydefaults"},
     "reset",
     false,
     false,
     "THE CONTROLS' SET TO DEFAULTS?",
     "DEFAULTS under the controls asks first: YES puts every key and the mouse's settings back.",
     "The question and YES/NO in the cut frame; the warning's two yellow lines under it."},
    {"defaults",
     {"options", "defaults"},
     "",
     false,
     false,
     "SET TO DEFAULTS? ASKS FIRST",
     "SETUP's DEFAULTS opens the question; YES puts every setting and key back.",
     "The question and YES/NO in the cut frame; the warning's two yellow lines under it."},
    {"setup",
     {"options"},
     "loadconfig",
     false,
     false,
     "SETUP'S DOORS, LOAD FOCUSED",
     "The game's doors, then ours; more than fit at the game's pitch, so drawn a little closer.",
     "Every door between the frames and over BACK; LOAD glows."},
    {"loadconfig",
     {"options", "loadconfig"},
     "cfg:q3config.cfg",
     false,
     false,
     "LOAD CONFIG LISTS THE FILES FOUND",
     "SETUP's LOAD: the configs in the player's folder and the packs, a row each; ENTER runs one.",
     "Five files in name order, q3config.cfg focused; BACK after them."},
    {"saveconfig",
     {"options", "saveconfig"},
     "file",
     false,
     false,
     "SAVE CONFIG WRITES A FILE BY NAME",
     "SETUP's SAVE: the name typed on the page; ENTER or SAVE writes the keys and settings there.",
     "The name reads duel beside its words; SAVE and BACK under it."},
    {"player",
     {"options", "setup"},
     "",
     false,
     false,
     "PLAYER SETTINGS",
     "NAME, HANDICAP and EFFECTS in the game's big letters, each value under its label; the "
     "figure's rows small under them; the name large along the bottom; MODEL opens the heads.",
     "The effects' marker sits on red; Sarge stands at the right holding the machine gun."},
    {"specify",
     {"multi", "specify"},
     "address",
     false,
     false,
     "SPECIFY SERVER",
     "The page a server's address is typed on: the address and the port from the screen's "
     "left third, FIGHT the corner's picture.",
     "The address's bar runs the field's width; the port reads 27960."},
    {"single",
     {"single"},
     "arena3",
     false,
     false,
     "CHOOSE LEVEL, A TIER'S ARENAS",
     "The single-player arenas as the game lays them out: the tier at the top left, its four "
     "pictures between the arrows, an arena won marked with the skill it was won at; the picked "
     "arena's name and its bots by head; the player's name and head with the medals round it; "
     "BACK, RESET, SKIRMISH and FIGHT along the bottom.",
     "TIER 2; the third picture framed and marked 3, the first marked 1; Q3DM3's long name over "
     "Orbb and Hunter; five medals round Sarge's head under UnnamedPlayer; four round buttons."},
    {"single-denied",
     {"single"},
     "prev",
     false,
     false,
     "CHOOSE LEVEL, A TIER NOT YET OPEN",
     "A tier past the first arena not yet won: ACCESS DENIED, no pictures, FIGHT dim.",
     "ACCESS DENIED in red where the pictures stand, no right arrow (the last tier); FIGHT is "
     "grey."},
    {"skill",
     {"single", "skill"},
     "fight",
     false,
     false,
     "DIFFICULTY",
     "The bots' skill for the arena picked: five words, the one picked white, its mark under them; "
     "FIGHT across from BACK.",
     "HURT ME PLENTY is white and the others red, the skill 3 mark under them, FIGHT lit."},
    {"spreset",
     {"single", "spreset"},
     "no",
     false,
     false,
     "RESET GAME?",
     "RESET on CHOOSE LEVEL asks first, with the game's warning; YES starts the ladder over.",
     "RESET GAME? and YES/NO in the cut frame, NO focused; the warning's four lines under it."},
    {"cinematics",
     {"cinematics"},
     "intro",
     false,
     false,
     "CINEMATICS",
     "The game's films by name: the logo and the opening film always lit, a tier's film once its "
     "tier is won, the closing film once the final arena is.",
     "TIER 1 and TIER 2 red like the logo and INTRO; TIER 3 to END dim."},
    {"host",
     {"multi", "host"},
     "map",
     false,
     false,
     "GAME SERVER'S RULES AS THE GAME LAYS THEM OUT",
     "The bots' skill and the places down the left (the player's own first), the picked map's "
     "picture top right in its glowing frame with its name and game type under it, the rules' "
     "rows under that, BACK and FIGHT along the bottom.",
     "Q3DM2 in the frame over Free For All; Human first, then Bot Grunt, Major, Visor; MAP is "
     "the focused row."},
    {"skirmish",
     {"single", "hostmap"},
     "pic2",
     false,
     false,
     "SKIRMISH, THE MAP FIRST",
     "SKIRMISH on CHOOSE LEVEL opens GAME SERVER's first step, as the game's: four maps between "
     "the frames, the game type under them, the arrows to the next four, the picked map's name "
     "large, BACK and NEXT.",
     "Q3DM2 framed and ringed with focus; Game Type: Free For All; Q3DM2 large under the arrows."},
    {"skirmish-rules",
     {"single", "hostmap", "host"},
     "map",
     false,
     false,
     "SKIRMISH, A MATCH AGAINST BOTS HERE",
     "NEXT on the first step: GAME SERVER without the rows only a server for others needs (its "
     "size, lobby, name, password and program); the game type, limits and map under the map's "
     "picture, the bots down the left, FIGHT.",
     "No MAX PLAYERS, LOBBY, HOST NAME, PASSWORD or SERVER rows; six rows under the picture."},
    {"hostctf",
     {"multi", "host"},
     "capturelimit",
     false,
     false,
     "GAME SERVER, A FLAG GAME'S LIMITS",
     "Capture the flag picked: CAPTURE LIMIT stands lit where FRAG LIMIT is dimmed, and "
     "FRIENDLY FIRE is offered as in every team game.",
     "FRAG LIMIT is dim; CAPTURE LIMIT reads 8 and is focused; FRIENDLY FIRE is lit."},
    {"hostbots",
     {"multi", "host"},
     "slot3",
     false,
     false,
     "GAME SERVER'S BOTS, A TEAM GAME",
     "The bots' skill in the game's five words, then the player's place and the eleven beside "
     "it down the left: the player's side's five, then the other side's six, each a bot by "
     "name, open or shut, its side in the third column.",
     "Bot Skill: Bring It On; the fourth place is focused and holds Visor, Blue; Sarge Red."},
    {"selectbot",
     {"multi", "host", "selectbot"},
     "pick7",
     false,
     false,
     "SELECT BOT BY HEAD",
     "ENTER on a place of GAME SERVER: the packs' bots by head, four by four, each name under its "
     "head; the place's own bot marked, the bots already seated elsewhere named in red.",
     "Major's head is marked as the place's; Grunt's name is red; the heads' focus ring pulses "
     "red (faint at this moment, Doom's); the arrows and ACCEPT under the grid."},
    {"playermodel",
     {"options", "setup", "playermodel"},
     "pick3",
     false,
     false,
     "PLAYER MODEL BY HEAD",
     "PLAYER SETTINGS' PLAYER MODEL: every figure in every skin the packs hold a head of, four by "
     "four, the worn one marked; at the right the worn figure built from its parts, holding the "
     "machine gun and turning, its name and skin under it.",
     "The first sixteen heads, Anarki's first; Sarge (worn, nothing set) standing at the right, "
     "facing out, SARGE and DEFAULT under him."},
    {"addbots",
     {"game", "addbots"},
     "bot",
     true,
     false,
     "ADD BOTS, IN AN ARENA",
     "A bot of the packs' lists by name, its skill in the game's five words, its side, ACCEPT.",
     "BOT is focused and names a bot of the lists; SKILL reads BRING IT ON; TEAM reads FREE."},
    {"removebots",
     {"game", "removebots"},
     "bot",
     true,
     false,
     "REMOVE BOTS, IN AN ARENA",
     "The bots of the match joined by name, two of one name told apart, and DELETE.",
     "BOT is focused and reads SARGE; DELETE is lit under it."},
    {"orders",
     {"game", "orders"},
     "order",
     true,
     false,
     "TEAM ORDERS, IN A FLAG GAME",
     "Everyone or one of the team's bots, then an order of the flag game, said in team chat.",
     "WHO reads Everyone; ORDER is focused and reads DEFEND THE BASE; GIVE ORDER is lit."},
};

// `figure`: the live figure the menu draws in the look's place for it (the player pages).
gl::Picture draw(const sm::Q3MenuArt& art, const ui::Menu& menu, const sm::OwnLookFrame& frame,
                 std::vector<ui::Rect>* hits, sm::PlayerView* figure = nullptr) {
  ui::Image target = ui::make_image(frame.width, frame.height, ui::Color{0.3F, 0.32F, 0.35F, 1});
  ui::DrawList dl;
  dl.begin(frame.width, frame.height);
  const sm::Q3Layout l = sm::layout_q3(menu, art, frame);
  sm::draw_q3(dl, menu, art, l, frame);
  if (figure != nullptr) {
    const ui::Rect at = sm::q3_look().figure(frame);
    if (const ui::Image* pic = figure->picture(static_cast<int>(at.w), static_cast<int>(at.h))) {
      ui::Box b;
      b.rect = at;
      b.image = pic;
      b.uv = {0, 0, static_cast<float>(pic->width), static_cast<float>(pic->height)};
      dl.box(b);
    }
  }
  *hits = l.items;
  ui::render(dl, target);
  gl::Picture pic;
  pic.width = target.width;
  pic.height = target.height;
  pic.rgba = std::move(target.rgba);
  return pic;
}

void run(gl::Lab& lab) {
  ge::vfs::SearchPath files;
  bool have_pack = false;
  for (std::string rest = lab.arg("pack"); !rest.empty();) {
    const size_t comma = rest.find(',');
    const std::string path = rest.substr(0, comma);
    rest = comma == std::string::npos ? std::string() : rest.substr(comma + 1);
    std::vector<uint8_t> bytes;
    std::string error;
    if (!read_whole(path, bytes) ||
        !ge::vfs::add_archive(&files, path, std::move(bytes), "baseq3", &error)) {
      lab.fail("se-q3-menu: the pack " + path + " does not read" +
                   (error.empty() ? std::string() : ": " + error),
               "next: pass --pack=<the game's pak0.pk3>");
      return;
    }
    have_pack = true;
  }
  const auto fixture = sm::q3_look_fixture();
  const sm::FindFile find = [&](std::string_view path, std::vector<uint8_t>& store) {
    store.clear();
    if (!have_pack) {
      const auto at = fixture.find(path);
      return at != fixture.end() ? std::span<const uint8_t>(at->second)
                                 : std::span<const uint8_t>();
    }
    const ge::vfs::FileRef* f = ge::vfs::find(files, path);
    if (f == nullptr || !ge::vfs::read(files, *f, &store, nullptr)) store.clear();
    return std::span<const uint8_t>(store);
  };
  const std::shared_ptr<const sm::Q3MenuArt> art = sm::load_q3_menu_art(find);
  if (art == nullptr) {
    lab.fail(
        "se-q3-menu: the packs do not hold the menu's letters (menu/art/font1_prop.tga, "
        "gfx/2d/bigchars.tga)",
        "next: pass --pack=<the game's pak0.pk3>");
    return;
  }
  const double t = std::atof(lab.arg("t").c_str());
  const int width = std::atoi(lab.arg("width").c_str());
  const int height = std::atoi(lab.arg("height").c_str());
  const std::vector<std::pair<std::string, std::string>> inputs = {
      {"pack", have_pack ? "the player's" : "none"}, {"t", lab.arg("t")}};
  gl::LabTable table{"What each page draws", {"page", "kind", "rows", "rows shown"}, {}};
  for (const Scene& s : kScenes) {
    ui::Menu menu = sm::build_menu(sm::q3_menu(), !s.alone);
    for (const char* page : s.pages) menu.open(page);
    // The hosting page's maps, as the window fills them from the files.
    if (ui::Page* host = menu.page("host"); host != nullptr)
      if (ui::Item* map = host->find("map"); map != nullptr) {
        map->choices = {"q3dm1", "q3dm2", "q3dm3", "q3dm4", "q3dm5", "q3dm6"};
        map->choice = 1;
      }
    // SKIRMISH's way in: the game's own hook sets the server-only rows aside and shows the maps
    // four at a time.
    if (std::string_view(s.id).starts_with("skirmish")) {
      const sm::Host bare{.table = &sm::q3_menu()};
      sm::q3_menu().act(bare, menu, {ui::EventKind::activated, "single", "skirmish"});
    }
    // The hosting page's game type and the limits it plays by, as `fill_host` leaves them: a
    // free for all's, or a flag game's in its own scene.
    if (ui::Page* host = menu.page("host"); host != nullptr) {
      const bool flags =
          std::string_view(s.id) == "hostctf" || std::string_view(s.id) == "hostbots";
      if (ui::Item* type = host->find("g_gametype"); type != nullptr) type->choice = flags ? 3 : 0;
      if (ui::Item* frags = host->find("fraglimit"); frags != nullptr) frags->disabled = flags;
      if (ui::Item* captures = host->find("capturelimit"); captures != nullptr) {
        captures->disabled = !flags;
        captures->choice = 5;
      }
      if (ui::Item* friendly = host->find("g_friendlyfire"); friendly != nullptr)
        friendly->disabled = !flags;
    }
    // PLAYER SETTINGS' name, as the page reads it from the setting when it opens.
    if (ui::Page* setup = menu.page("setup"); setup != nullptr)
      if (ui::Item* name = setup->find("name"); name != nullptr) name->entry = "Visor";
    // CUSTOMIZE CONTROLS' keys on every tab, as the game's own config binds them (`refresh` reads
    // the binds).
    {
      constexpr std::pair<std::string_view, const char*> kKeys[] = {
          {"+showscores", "TAB"},  {"+use", "ENTER"},        {"+speed", "SHIFT"},
          {"+forward", "UPARROW"}, {"+back", "DOWNARROW"},   {"+moveleft", ","},
          {"+moveright", "."},     {"+moveup", "SPACE"},     {"+movedown", "C"},
          {"+left", "LEFTARROW"},  {"+right", "RIGHTARROW"}, {"+strafe", "ALT"},
          {"+lookup", "PGDN"},     {"+lookdown", "DEL"},     {"+mlook", "/"},
          {"centerview", "END"},   {"+attack", "CTRL"},      {"weapprev", "["},
          {"weapnext", "]"},       {"+gesture", "MOUSE3"},   {"messagemode", "T"}};
      const auto moves = sm::controls_of(sm::q3_menu());
      for (const char* id : {"controls", "controls_move", "controls_shoot", "controls_misc"})
        if (ui::Page* keys = menu.page(id); keys != nullptr)
          for (size_t i = 0; i < moves.size(); i++)
            if (ui::Item* row = keys->find("c" + std::to_string(i)); row != nullptr) {
              std::string key = "---";
              for (const auto& [command, k] : kKeys)
                if (command == moves[i].command) key = k;
              if (moves[i].command.starts_with("weapon "))
                key = std::string(moves[i].command.substr(7));
              row->choices = {key};
            }
    }
    // CHOOSE LEVEL's rows, as the arena lists fill them.
    if (ui::Page* single = menu.page("single"); single != nullptr) {
      const auto set = [&](const char* id, std::vector<std::string> words, int choice, bool dim) {
        if (ui::Item* it = single->find(id); it != nullptr) {
          it->choices = std::move(words);
          it->choice = choice;
          it->disabled = dim;
        }
      };
      const bool shut = std::string_view(s.id) == "single-denied";
      set("tier", {"TRAINING", "TIER 1", "TIER 2"}, shut ? 2 : 1, false);
      set("map", {"q3dm1", "q3dm2", "q3dm3", "q3tourney1"}, shut ? 0 : 2, shut);
      set("score", {shut ? "NONE" : "10"}, 0, shut);
      set("bots", {shut ? "NONE" : "ORBB HUNTER"}, 0, shut);
      if (ui::Item* fight = single->find("fight"); fight != nullptr) fight->disabled = shut;
      if (ui::Item* next = single->find("next"); next != nullptr) next->disabled = shut;
      for (int k = 1; k <= 4; ++k)
        if (ui::Item* it = single->find("arena" + std::to_string(k)); it != nullptr) {
          it->text = shut ? std::string() : single->find("map")->choices[size_t(k - 1)];
          it->disabled = shut;
        }
      // The ladder's record as the page's fill keeps it: two arenas won (at skills 1 and 3), the
      // medals counted so far; the arena's bots by the figures the packs' lists give them, and the
      // player as Sarge.
      const auto head = [&](std::string_view look) {
        return have_pack ? sm::q3_head_picture(files, look) : std::string();
      };
      std::vector<std::pair<std::string, std::string>> foes;
      if (!shut)
        for (const char* who : {"Orbb", "Hunter"})
          foes.emplace_back(head(have_pack ? sm::q3_bot_model(files, who) : std::string()), who);
      for (auto& [pic, name] : foes)
        for (char& c : name) c = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
      sm::q3_levels_shown() = {.won_at = shut ? std::vector<int>{} : std::vector<int>{1, 0, 3, 0},
                               .medals = {1, 4, 2, 0, 200, 1},
                               .opponents = std::move(foes),
                               .player_head = head("sarge"),
                               .title = shut ? std::string() : "Q3DM3: ARENA OF DEATH",
                               .set = 1,
                               .shut = shut};
      if (ui::Item* player = single->find("player"); player != nullptr)
        player->text = "UnnamedPlayer";
    }
    // LOAD CONFIG's files, as the page lists them when it opens; SAVE CONFIG's name typed.
    if (ui::Page* load = menu.page("loadconfig"); load != nullptr)
      sm::fill_load_config(*load, std::vector<std::string>{"autoexec.cfg", "default.cfg",
                                                           "duel.cfg", "q3config.cfg", "rail.cfg"});
    if (ui::Page* save = menu.page("saveconfig"); save != nullptr)
      if (ui::Item* name = save->find("file"); name != nullptr) name->entry = "duel";
    // CINEMATICS' films, as the page's fill lights them: the first two tiers' films seen.
    if (ui::Page* films = menu.page("cinematics"); films != nullptr)
      sm::q3_fill_cinematics("\\tier1\\1\\tier2\\1", *films);
    // DIFFICULTY's rows, as the page's fill lights the skill `g_spSkill` holds.
    if (ui::Page* skill = menu.page("skill"); skill != nullptr)
      for (ui::Item& it : skill->items) it.on = it.id == "skill3";
    // SELECT BOT's first sixteen bots of the packs, as `fill_select_bot` shows them for the place
    // Major holds, with Grunt seated in another.
    if (ui::Page* heads = menu.page("selectbot"); heads != nullptr) {
      const char* const names[] = {"Anarki", "Biker", "Bitterman", "Bones",   "Crash",  "Daemia",
                                   "Doom",   "Gorre", "Grunt",     "Hossman", "Hunter", "Keel",
                                   "Klesk",  "Lucy",  "Major",     "Mynx"};
      sm::Q3BotsShown& shown = sm::q3_bots_shown();
      shown.heads.clear();
      for (size_t k = 0; k < std::size(names); k++) {
        shown.heads.emplace_back(
            have_pack ? sm::q3_head_picture(files, sm::q3_bot_model(files, names[k])) : "",
            names[k]);
        if (ui::Item* it = heads->find("pick" + std::to_string(k + 1))) {
          it->text = names[k];
          it->disabled = false;
        }
      }
      shown.picked = "Major";
      shown.seated = {"Grunt"};
      if (ui::Item* prev = heads->find("prev")) prev->disabled = true;
    }
    // PLAYER MODEL's heads, as the page fills them from the packs (no figure set: Sarge worn).
    if (ui::Page* models = menu.page("playermodel");
        models != nullptr && std::string_view(s.id) == "playermodel")
      sm::q3_fill_model_page(sm::Host{.files = have_pack ? &files : nullptr}, *models);
    // The controls' name under their rows: the game's own name for a player who never set one.
    if (std::string_view(s.id).starts_with("controls"))
      sm::q3_models_shown().player = "UnnamedPlayer";
    // GAME SERVER's bots, as `fill_host_bots` sets them (sides in the flag game's scenes), and
    // the player's name.
    if (ui::Page* bots = menu.page("host"); bots != nullptr) {
      const char* const start[] = {"Grunt", "Major", "Visor", "----", "----", "Sarge",
                                   "Grunt", "Major", "Visor", "----", "----"};
      const bool sides =
          std::string_view(s.id) == "hostctf" || std::string_view(s.id) == "hostbots";
      for (int n = 1; n <= 11; n++) {
        ui::Item* it = bots->find("slot" + std::to_string(n));
        if (it == nullptr) continue;
        it->text =
            std::string(sides ? n <= 5 ? "BLUE " : "RED " : "") + "PLAYER " + std::to_string(n + 1);
        it->choices = {"OPEN", "----", start[n - 1]};
        it->choice = std::string_view(start[n - 1]) == "----" ? 1 : 2;
      }
      sm::q3_host_maps_shown().player = "Visor";
    }
    // ADD BOTS's rows, as the packs' bot lists fill them.
    if (ui::Page* add = menu.page("addbots"); add != nullptr) {
      if (ui::Item* bot = add->find("bot"); bot != nullptr) {
        bot->choices = have_pack ? sm::q3_bot_names(files)
                                 : std::vector<std::string>{"Anarki", "Doom", "Sarge"};
        bot->choice = 0;
      }
      if (ui::Item* side = add->find("side"); side != nullptr) side->choices = {"FREE"};
    }
    // REMOVE BOTS's and TEAM ORDERS's rows, as the match joined fills them.
    if (ui::Page* remove = menu.page("removebots"); remove != nullptr)
      if (ui::Item* bot = remove->find("bot"); bot != nullptr) {
        bot->choices = {"Sarge", "Sarge#2", "Anarki"};
        bot->choice = 0;
      }
    if (ui::Page* orders = menu.page("orders"); orders != nullptr) {
      if (ui::Item* who = orders->find("who"); who != nullptr) {
        who->choices = {"Everyone", "Sarge", "Anarki"};
        who->choice = 0;
      }
      if (ui::Item* order = orders->find("order"); order != nullptr) {
        order->choices = shooters_edge::hud::q3_order_names(4);
        order->choice = 1;
      }
    }
    if (s.focus[0] != 0)
      menu.focus(s.focus);
    else
      menu.move_focus(1);
    const sm::OwnLookFrame frame{width, height, t, s.arena, s.arena};
    std::vector<ui::Rect> hits;
    // PLAYER SETTINGS', PLAYER MODEL's and the controls' figure, built from the packs and turned
    // a little, as the menu draws it.
    sm::PlayerView figure;
    const bool live = have_pack && (std::string_view(s.id) == "playermodel" ||
                                    std::string_view(s.id) == "player" ||
                                    std::string_view(s.id).starts_with("controls"));
    if (live) {
      const sm::FigureBook& book = sm::q3_figure_book();
      figure.set_files(&files, std::vector<uint8_t>(768, 0));
      sm::FigureLook look;
      look.mesh = book.mesh;
      look.model = "sarge";
      look.model_skin = "default";
      figure.set_look(look);
      figure.hold(20, 0.4);
    }
    const gl::Picture pic = draw(*art, menu, frame, &hits, live ? &figure : nullptr);
    // A pack's pictures are the player's: their pixels are shown, never hashed.
    lab.shot({s.id, s.title, s.caption, s.look_for, inputs}, pic,
             have_pack ? gl::Det::measured : gl::Det::deterministic);
    int shown = 0;
    for (const ui::Rect& r : hits) shown += r.w > 0 ? 1 : 0;
    const sm::Q3Layout l = sm::layout_q3(menu, *art, frame);
    const char* kinds[] = {"root", "doors", "arena", "rows"};
    table.rows.push_back({s.id, kinds[static_cast<int>(l.kind)],
                          std::to_string(menu.top().items.size()), std::to_string(shown)});
    lab.metric(std::string(s.id) + ".shown", shown, "count");
  }
  // SELECT GAME drawn by the look itself: the games, the one playing in focus, then its own list
  // with more packs than fit, scrolled to the last.
  for (const bool own_list : {false, true}) {
    sm::GamesPage games;
    std::vector<sm::GameRow> rows = {
        {.id = "q1", .install = "quake", .edition = "Shareware"},
        {.id = "q2", .install = "quake2"},
        {.id = "q3", .install = "quake3", .edition = "Full game", .playing = true},
        {.id = "q3", .install = "quake3", .pack = "missionpack", .pack_name = "Team Arena"}};
    for (int k = 1; k <= 20; ++k)
      rows.push_back({.id = "q3",
                      .install = "quake3",
                      .pack = "pack" + std::to_string(k),
                      .pack_name = "Pack " + std::to_string(k)});
    games.set_games(std::move(rows));
    games.open();
    if (own_list) {
      ui::MenuInput in;
      in.accept = true;
      games.input(in);
      in = {};
      in.up = true;  // from the first round to the last
      games.input(in);
    }
    ui::DrawList list;
    list.begin(width, height);
    sm::draw_q3_games(list, games, *art, {width, height, t, false, false});
    ui::Image img = ui::make_image(width, height, ui::Color{0, 0, 0, 1});
    ui::render(list, img);
    gl::Picture shot;
    shot.width = img.width, shot.height = img.height;
    shot.rgba = std::move(img.rgba);
    lab.shot({own_list ? "game-list" : "games",
              own_list ? "ONE GAME'S OWN LIST, SCROLLED" : "SELECT GAME IN THE GAME'S LETTERS",
              own_list ? "The original game, its mission pack and twenty more: sixteen rows show, "
                         "scrolled to the last, which rows those are under them."
                       : "SELECT GAME drawn by the look: the banner over the two frames, each game "
                         "and its edition a row of the small letters, ADD GAME last, whose the "
                         "games are along the rights line.",
              "the focused row yellow behind its arrow, no row on the dark red foot", inputs},
             shot, have_pack ? gl::Det::measured : gl::Det::deterministic);
    lab.metric(own_list ? "game-list.problems" : "games.problems",
               static_cast<double>(games.problems().size()), "count");
  }
  {
    // The recordings' page the look draws itself: none to list, then the game's own recordings.
    for (const bool packed : {false, true}) {
      ge::replay::RecordingsPage demos;
      ge::replay::RecordingsSetup with;
      if (packed) {
        std::vector<ge::replay::RecordingFacts> rows;
        for (int k = 1; k <= 20; ++k) {
          ge::replay::RecordingFacts f;
          f.path = "demos/duel" + std::to_string(k) + ".dm_68";
          f.name = "duel" + std::to_string(k) + ".dm_68";
          f.map = "arena" + std::to_string(k % 4), f.mode = "1on1";
          f.start_s = 1704110400 + 86400 * k, f.duration_ms = 600000;
          f.players = {{.name = "ada", .team = {}, .score = 10 + k, .ping = 20, .minutes = 10},
                       {.name = "eli", .team = {}, .score = k, .ping = 40, .minutes = 10}};
          f.read = ge::replay::ReadState::ok;
          rows.push_back(std::move(f));
        }
        with.packed = std::move(rows);
      }
      demos.open(std::move(with));
      if (packed) {
        ge::replay::RecordingsInput down;
        down.down = true;
        for (int k = 0; k < 16; ++k) demos.input(down);
      }
      ui::DrawList page;
      page.begin(width, height);
      demos.draw(page, sm::q3_look().letters(art.get(), page, {width, height, t, false, false}));
      ui::Image under = ui::make_image(width, height, ui::Color{0, 0, 0, 1});
      ui::render(page, under);
      gl::Picture framed;
      framed.width = under.width, framed.height = under.height;
      framed.rgba = std::move(under.rgba);
      if (!packed)
        lab.shot({"recordings", "DEMOS WITH NONE TO LIST",
                  "DEMOS as the game lays it out with nothing to list: the banner over the frames, "
                  "NO DEMOS FOUND. on its bar, the arrows under it, BACK in the corner.",
                  "NO DEMOS FOUND. top left, the arrows at the foot, no PLAY", inputs},
                 framed, have_pack ? gl::Det::measured : gl::Det::deterministic);
      else
        lab.shot(
            {"recordings-packs", "DEMOS IN THE GAME'S LETTERS",
             "Recordings by day, map, mode and how they ended, the seventeenth picked: its "
             "scores under the list, the search and SELECT FOLDER over it, PLAY in the corner.",
             "a row on the bar, two scores under the list, PLAY bottom right", inputs},
            framed, have_pack ? gl::Det::measured : gl::Det::deterministic);
      lab.metric(packed ? "recordings-packs.problems" : "recordings.problems",
                 static_cast<double>(demos.problems().size()), "count");
    }
  }
  // The server browser the look draws itself, over servers of the lab's own.
  {
    namespace gn = ge::net;
    constexpr std::string_view kServers[] = {
        ("!The Longest Yard all day|q3dm17|6|8|0|Ada:21:48|Brisk:17:66|Moss:12:32"
         "|Tally:9:104|Rook:4:55|Vex:-1:81"),
        "!Tourney night|q3tourney2|2|2|1",
        "!Camping Grounds team|q3dm6|5|12|3",
        "!Flags at the Courtyard|q3ctf2|8|8|4",
        "!An empty arena|q3dm1|0|16|osp",
    };
    gn::SimNetwork net = gn::make_sim_network(1, gn::LinkConditions{});
    std::vector<gn::Transport> hosts(std::size(kServers));
    for (size_t i = 0; i < hosts.size(); ++i)
      gn::open_sim_transport(hosts[i], net, gn::sim_address(static_cast<uint32_t>(5 + i), 27960));
    gn::Transport browser;
    gn::open_sim_transport(browser, net, gn::sim_address(1, 27001));
    sm::ServersPage servers;
    servers.game.query = {lab_status, lab_reply, nullptr, nullptr};
    servers.game.list_net = &browser;
    servers.game.lan_first = 27960;
    servers.game.lan_last = 27960;
    const bool opened = servers.open();
    int64_t now = 0;
    for (int step = 0; opened && step < 90; ++step) {
      now += 16000;
      gn::sim_advance(net, now);
      for (size_t i = 0; i < hosts.size(); ++i) {
        uint8_t ask[64];
        gn::Address from;
        while (gn::transport_receive(hosts[i], ask, sizeof ask, from, now) >= 0)
          gn::transport_send(hosts[i], from, reinterpret_cast<const uint8_t*>(kServers[i].data()),
                             kServers[i].size(), now);
      }
      servers.frame(0.016);
    }
    ui::DrawList page;
    page.begin(width, height);
    sm::draw_q3_servers(page, servers, *art, {width, height, t, false, false});
    ui::Image under = ui::make_image(width, height, ui::Color{0, 0, 0, 1});
    ui::render(page, under);
    gl::Picture shot;
    shot.width = under.width, shot.height = under.height;
    shot.rgba = std::move(under.rgba);
    lab.shot({"servers", "ARENA SERVERS AS THE GAME LAYS IT OUT",
              "JOIN A GAME over the whole window in the look's letters: what is shown and in what "
              "order under the title, five servers of the lab's own, the selected server's map "
              "picture, mode and players beside them, the round buttons along the bottom.",
              "five rows of name, map, mode, players and ping, the first on its bar; its six "
              "players by score with their pings; five round buttons, none over the words",
              inputs},
             shot, have_pack ? gl::Det::measured : gl::Det::deterministic);
    lab.metric("servers.rows", static_cast<double>(servers.rows().size()), "count");
  }
  // THE SCREEN AFTER A SINGLE-PLAYER ARENA (q3_postgame.hpp): a report of the lab's own, the
  // person second of four, at three moments: the stand, an award shown, the buttons.
  {
    sm::Q3Report report;
    if (!sm::q3_report_read("postgame 4 3 62 2 1 0 31 0 1 0 15 3 1 12 0 2 9 2 3 4 \"q3dm7\" "
                            "\"Hunter\" \"You\" \"Sarge\" \"Bitterman\"",
                            report)) {
      lab.fail("se-q3-menu: the lab's own report did not read",
               "next: read q3_report_read (games/q3/menu/q3_postgame.cpp). Skill: ui.");
      return;
    }
    std::string tally = "\\a4\\90";  // 90 frags before this arena: this one passes a hundred
    std::vector<sm::Q3Award> awards = sm::q3_report_awards(report, tally);
    const size_t earned = awards.size();
    sm::Q3PostgameArt pg = sm::q3_postgame_art(find);
    const sm::OwnLookFrame frame{width, height, t, true, false};
    const ui::Image* backdrop = art->shot("q3dm7");
    struct Moment {
      const char* id;
      const char* title;
      double at;  // seconds the screen has been up
      const char* says;
      const char* shows;
    };
    const Moment moments[] = {
        {"postgame-stand", "THE STAND: THE FIRST THREE'S NAMES", 2.0,
         "The first three's names under the stand, the winner a line above the other two, and "
         "the placings three at a time along the top right.",
         "three names low on the screen; three placings top right"},
        {"postgame-award", "AN AWARD SHOWN", 5.0 + 2.0 * 1 + 0.4,
         "The second award's name fading over the row of medals, each medal's count under it in "
         "yellow.",
         "a name across the top; two medals with their counts"},
        {"postgame-buttons", "MENU, REPLAY AND NEXT", 14.0,
         "Every medal earned along the top, the three buttons along the bottom, REPLAY lit: the "
         "person did not win.",
         "medals along the top; three buttons, the middle one lit"},
    };
    for (const Moment& m : moments) {
      sm::Q3PostgameScreen screen = sm::q3_postgame_open(report, awards);
      const int steps = static_cast<int>(m.at / 0.05);
      for (int k = 0; k < steps; k++) {
        sm::q3_postgame_step(screen, {}, 0.05, frame);
        screen.sounds.clear();
      }
      ui::DrawList page;
      page.begin(width, height);
      if (backdrop != nullptr) {
        ui::Box b;
        b.rect = {0, 0, static_cast<float>(width), static_cast<float>(height)};
        b.fill = ui::solid(ui::Color{0.45f, 0.45f, 0.45f, 1});
        b.image = backdrop;
        b.uv = {0, 0, static_cast<float>(backdrop->width), static_cast<float>(backdrop->height)};
        b.feather = 0;
        page.box(b);
      }
      sm::q3_postgame_draw(screen, pg, page, frame);
      ui::Image under = ui::make_image(width, height, ui::Color{0, 0, 0, 1});
      ui::render(page, under);
      gl::Picture shot;
      shot.width = under.width, shot.height = under.height;
      shot.rgba = std::move(under.rgba);
      lab.shot({m.id, m.title, m.says, m.shows, inputs}, shot,
               have_pack ? gl::Det::measured : gl::Det::deterministic);
    }
    lab.metric("postgame.awards", static_cast<double>(earned), "count");
    // The way out: EXIT GAME?'s YES shows the makers' names until a key quits.
    if (pg.look) {
      ui::DrawList page;
      page.begin(width, height);
      sm::q3_credits_draw(*pg.look, page, frame);
      ui::Image under = ui::make_image(width, height, ui::Color{0, 0, 0, 1});
      ui::render(page, under);
      gl::Picture shot;
      shot.width = under.width, shot.height = under.height;
      shot.rgba = std::move(under.rgba);
      lab.shot({"credits", "THE CREDITS",
                "After EXIT GAME? is answered YES: each trade's heading and its names in white "
                "capitals down the black screen, two red lines in the small letters at the foot.",
                "white lines centred down the screen; two red lines near the bottom", inputs},
               shot, have_pack ? gl::Det::measured : gl::Det::deterministic);
      // A game left for a reason: the main page shows it until a key.
      ui::DrawList box;
      box.begin(width, height);
      sm::q3_error_draw(*pg.look, "Server disconnected for unknown reason", box, frame);
      ui::Image boxed = ui::make_image(width, height, ui::Color{0, 0, 0, 1});
      ui::render(box, boxed);
      gl::Picture told;
      told.width = boxed.width, told.height = boxed.height;
      told.rgba = std::move(boxed.rgba);
      lab.shot({"error", "A GAME LEFT FOR A REASON",
                "The reason the last game was left, over the main page's emblem and under its "
                "banner, in place of the rows, until a key is pressed.",
                "the banner, one white line in the middle, no rows", inputs},
               told, have_pack ? gl::Det::measured : gl::Det::deterministic);
    }
  }
  lab.table(std::move(table), gl::Det::deterministic);
}

const gl::LabSpec kSpec{
    "se-q3-menu",
    gl::LabKind::picture,
    "game:shooters_edge",
    "Quake III Arena's menu in its own look (games/q3/menu/q3_look.hpp): root, doors, arena, "
    "settings",
    "ui",
    "Does every page of Quake III Arena's menu read in the game's own letters and pictures, each "
    "part where the game puts it?",
    {{"pack", "", "the game's packs to draw with (comma-separated paths to .pk3 files)"},
     {"t", "0.35", "the moment drawn, seconds (the flames, the sway, the pulse)"},
     {"width", "640", "the picture's width, px"},
     {"height", "480", "the picture's height, px"}},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
