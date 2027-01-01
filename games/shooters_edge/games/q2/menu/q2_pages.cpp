// Copyright (C) 2003-2008 Andrey Nazarov (GPL-2.0-or-later): the setup pages' rows (their words,
// settings and ranges).
// Changed for gameengine2: kept as data in this engine's own tables; every routine is ours.
//
// Quake II's main menu (`q2_menu`, q2_pages.hpp): its own pages and rows in Quake II's words, laid
// over the pages Shooter's Edge shares with Quake (classic enhance, the held weapon, the ranked
// game, the questions). A page Quake II defines here replaces Quake's page of the same id.
//
// - The root holds Quake II's five rows (game, multiplayer, options, video, quit) after SELECT
//   GAME; its quit asks first, on the game's quit picture.
// - Its pages stand where the game stood them (q2_menu_look.hpp); a page's rows beyond the game's
// go on
//   a page of their own (MULTIPLAYER's more...).
// - The game page starts a new game at one of four skills, loads, saves and opens the credits;
//   the deathmatch flags page toggles one bit of `dmflags` a row (`Entry::bit`, some rows
//   inverted: "allow health" is the bit cleared).
// - OPTIONS holds the game's own settings (volume, music, mouse, run, look, crosshair) and opens
//   CUSTOMIZE CONTROLS, the game's key actions in its order (the commands its game knows:
//   `weapnext`, `inven`, `invuse`, `help`); our other keys (`weapprev`, `pause`, `score`, chat)
//   are on MORE KEYS, and our setup pages (input, weapon bindings (`use <item>`), sound, effects,
//   the rail trail, screen, crosshair, remix, ruleset, server) on MORE OPTIONS; DOWNLOAD
//   OPTIONS opens from PLAYER SETUP, as in the game. A key
//   row shows its keys as "a or b", "???" with none (`Entry::bind`).
// - START SERVER is built from Quake's hosting rows: the game's in its order and words, the rest
//   on `hostmore` (START writes both); the address book types nine servers, the rest on the next.
// - ESCAPE in a level opens the compact in-game page `game` (`MenuTable::in_level`).
// - Every row whose setting the game does not have yet is dimmed by its `needs`, so it lights up
//   the day the setting is registered.
//
// ge:summary Quake II's main menu table: its pages, rows, key rows, dmflags bits and in-game page
// ge:keywords q2-menu quake-ii menu pages dmflags gameflags key-bindings weapon-bindings
// ge:keywords more-keys more-options customize-controls
// ge:keywords input-setup sound-setup effects-setup railtrail screen-setup crosshair-setup
// ge:keywords downloads address-book adr0
// ge:keywords in-game-page skill easy medium hard nightmare
// ge:skill ui console
// ge:test tests/shooters_edge_menu_test.cpp
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/games/q2/menu/q2_pages.hpp"

#include "shooters_edge/games/q2/menu/q2_menu_look.hpp"
#include "shooters_edge/menu/crosshair_preview.hpp"

namespace shooters_edge::menu {

namespace {

using ge::ui::ItemKind;

constexpr Choice kWindowed[] = {{"windowed", "0"}};  // then each mode of vid_modelist
constexpr Choice kDriver[] = {{"software", "soft"}, {"OpenGL", "gl"}};
constexpr Choice kFovScale[] = {{"vert-", "0"}, {"hor+", "1"}};
constexpr Choice kMsaa[] = {{"no", "0"}, {"2x MSAA", "2"}, {"4x MSAA", "4"}, {"8x MSAA", "8"}};
constexpr Choice kFilter[] = {{"nearest", "GL_NEAREST"},
                              {"linear", "GL_LINEAR"},
                              {"bilinear", "GL_LINEAR_MIPMAP_NEAREST"},
                              {"trilinear", "GL_LINEAR_MIPMAP_LINEAR"}};
constexpr Choice kAniso[] = {{"no", "1"}, {"2x", "2"}, {"4x", "4"}, {"8x", "8"}, {"16x", "16"}};
constexpr Choice kIntensity[] = {{"1x", "1"}, {"2x", "2"}, {"3x", "3"}};
constexpr Choice kSoundEngine[] = {{"no sound", "0"}, {"software", "1"}, {"OpenAL", "2"}};
constexpr Choice kAmbient[] = {{"no", "0"}, {"yes", "1"}, {"player's own", "2"}};
constexpr Choice kChatBeep[] = {{"disabled", "0"}, {"default", "1"}, {"alternative", "2"}};
constexpr Choice kDynamic[] = {{"no", "0"}, {"yes", "1"}, {"switchable", "2"}};
constexpr Choice kShadows[] = {{"no", "0"}, {"yes", "1"}, {"fade", "2"}};
constexpr Choice kDemoBar[] = {{"no", "0"}, {"yes", "1"}, {"verbose", "2"}};
constexpr Choice kScale[] = {{"auto", "0"}, {"1x", "1"}, {"2x", "2"}, {"4x", "4"}};
constexpr Choice kCrosshair[] = {{"none", "0"}, {"cross", "1"}, {"dot", "2"}, {"angle", "3"}};
constexpr Choice kChScale[] = {{"0.5x", "0.5"}, {"1x", "1"}, {"2x", "2"}};
// OPTIONS' own spins, in the game's words.
constexpr Choice kDisabledEnabled[] = {{"disabled", "0"}, {"enabled", "1"}};
constexpr Choice kSoundQuality[] = {{"low", "1"}, {"high", "0"}};
constexpr Choice kCompatibility[] = {{"max compatibility", "0"}, {"max performance", "1"}};
constexpr Choice kInvertMouse[] = {{"no", "0.022"}, {"yes", "-0.022"}};
// PLAYER SETUP's connect speed: the line's `rate` by its kind.
constexpr Choice kRate[] = {{"28.8 Modem", "2500"},
                            {"33.6 Modem", "3200"},
                            {"Single ISDN", "5000"},
                            {"Dual ISDN/Cable", "10000"},
                            {"T1/LAN", "25000"}};
constexpr Choice kHand[] = {{"right", "0"}, {"left", "1"}, {"center", "2"}};
// What the game saves unasked (`cfg_save_auto`).
constexpr Choice kSaveOnExit[] = {{"off", "0"}, {"yes", "1"}, {"per game", "2"}};
// The competition rulesets (shooters_edge/classic/rulesets.hpp's Quake II book, in its order).
constexpr Choice kRulesets[] = {
    {"none", "default"}, {"competition", "competition"}, {"duel", "duel"}};
// Whose the monsters are (profiles/remix_monsters.hpp).
constexpr Choice kRemixMonsters[] = {
    {"own", ""}, {"Quake", "q1"}, {"Quake II", "q2"}, {"Wolfenstein", "rtcw"}};
constexpr Choice kRemixMatch[] = {{"own", "0"}, {"as replaced", "1"}};
constexpr Choice kRemixItems[] = {{"own", ""},
                                  {"Quake", "q1"},
                                  {"Quake II", "q2"},
                                  {"Quake III Arena", "q3"},
                                  {"Wolfenstein", "rtcw"},
                                  {"Shooter's Edge", "se"}};
// Whose the figures, the movement, the menu or the crosshair are: every game's is offered.
constexpr Choice kRemixMoves[] = {{"own", ""},
                                  {"Quake", "q1"},
                                  {"Quake II", "q2"},
                                  {"Quake III Arena", "q3"},
                                  {"Wolfenstein", "rtcw"}};
// Whose the menus are: Shooter's Edge's own with the remix off too.
constexpr Choice kRemixMenus[] = {
    {"own", ""},        {"Shooter's Edge", "se"},  {"Quake", "q1"},
    {"Quake II", "q2"}, {"Quake III Arena", "q3"}, {"Wolfenstein", "rtcw"}};
// Whose the sounds are (profiles/remix_sounds.hpp's pairs).
constexpr Choice kRemixSounds[] = {
    {"own", ""}, {"Quake", "q1"}, {"Quake II", "q2"}, {"Wolfenstein", "rtcw"}};
// The announcer and the awards: Quake III Arena's alone, or the played game's own.
constexpr Choice kRemixVoice[] = {{"own", ""}, {"Quake III Arena", "q3"}};
constexpr Choice kRemixFlag[] = {{"own", ""}, {"Quake II", "q2"}};
constexpr Choice kRemixOnOff[] = {{"no", "0"}, {"yes", "1"}};

// A toggle of client cvar `id`.
constexpr Entry toggle(std::string_view page, std::string_view id, std::string_view text,
                       bool inverted = false) {
  return {.page = page,
          .id = id,
          .text = text,
          .kind = ItemKind::toggle,
          .needs = id,
          .target = Target::client,
          .inverted = inverted};
}
// The mouse pointer: the menu names the numbers (menu/pointers.hpp).
constexpr Choice kPointers[] = {{"system", "0"}, {"1", "1"}, {"2", "2"}, {"3", "3"}};
// A spin of client cvar `id` over `choices`.
constexpr Entry spin(std::string_view page, std::string_view id, std::string_view text,
                     std::span<const Choice> choices) {
  return {.page = page,
          .id = id,
          .text = text,
          .kind = ItemKind::choice,
          .needs = id,
          .target = Target::client,
          .choices = choices};
}
// A slider of client cvar `id`; `reversed` when the number falls to the right.
constexpr Entry slide(std::string_view page, std::string_view id, std::string_view text, double min,
                      double max, double step, bool reversed = false) {
  return {.page = page,
          .id = id,
          .text = text,
          .kind = ItemKind::slider,
          .needs = id,
          .reversed = reversed,
          .target = Target::client,
          .min = min,
          .max = max,
          .step = step};
}
// A key row binding `command`.
constexpr Entry key(std::string_view page, std::string_view id, std::string_view text,
                    std::string_view command) {
  return {.page = page, .id = id, .text = text, .kind = ItemKind::choice, .bind = command};
}
// A deathmatch flag: one bit of the server's `dmflags`.
constexpr Entry flag(std::string_view id, std::string_view text, int bit, bool inverted = false) {
  return {.page = "gameflags",
          .id = id,
          .text = text,
          .kind = ItemKind::toggle,
          .needs = "dmflags",
          .target = Target::server,
          .bit = bit,
          .inverted = inverted};
}
// A row opening `page`.
constexpr Entry opens(std::string_view page, std::string_view id, std::string_view text,
                      std::string_view to, std::string_view needs = {}) {
  return {.page = page, .id = id, .text = text, .opens = to, .needs = needs};
}
// A new single-player game at `skill`.
constexpr Entry skill(std::string_view id, std::string_view text, std::string_view line) {
  return {
      .page = "single", .id = id, .text = text, .line = line, .needs = "newgame", .closes = true};
}
// A row of the address book: server `id` (`adr0`..`adr15`), its address typed in the row's box.
constexpr Entry book(std::string_view page, std::string_view id) {
  return {.page = page,
          .id = id,
          .kind = ItemKind::text,
          .hint = "A server JOIN A GAME always asks: host:port.",
          .needs = id,
          .target = Target::client};
}
// The teams a deathmatch plays in, two bits of `dmflags` from the sixth.
constexpr Choice kTeams[] = {{"disabled", "0"}, {"by skin", "1"}, {"by model", "2"}};
constexpr Entry back(std::string_view page) {
  return {.page = page, .id = "back", .text = "back", .kind = ItemKind::back};
}

constexpr Entry kQ2[] = {
    // The root.
    {.page = "main",
     .id = "games",
     .text = "SELECT GAME",
     .hint = "Pick the game you play and find it on this computer."},
    opens("main", "single", "game", "single"),
    opens("main", "multi", "multiplayer", "multi"),
    {.page = "main", .id = "demos", .text = "demos", .needs = "playdemo"},
    opens("main", "films", "films", "films", "movie_play"),
    opens("main", "options", "options", "options"),
    opens("main", "video", "video", "video"),
    {.page = "main", .id = "quit", .text = "quit", .opens = "quit"},

    // game: a new game at a skill (nightmare where the game leaves a blank row), a save, the
    // credits.
    skill("easy", "easy", "sv skill 0; newgame"),
    skill("medium", "medium", "sv skill 1; newgame"),
    skill("hard", "hard", "sv skill 2; newgame"),
    skill("nightmare", "nightmare", "sv skill 3; newgame"),
    opens("single", "load", "load game", "load", "load"),
    opens("single", "save", "save game", "save", "save"),
    opens("single", "credits", "credits", "credits"),
    back("single"),
    back("credits"),

    // multiplayer: the game's three rows, then the other ways to a game on a page of their own.
    {.page = "multi",
     .id = "join",
     .text = "join network server",
     .hint = "Servers on the LAN, the masters and the hub.",
     .needs = "connect"},
    opens("multi", "host", "start network server", "host", "sv"),
    opens("multi", "setup", "player setup", "setup"),
    {.page = "multi", .id = "gap", .kind = ItemKind::label},
    opens("multi", "more", "more...", "multimore"),
    back("multi"),
    {.page = "multimore",
     .id = "q2servers",
     .text = "browse q2servers.com",
     .hint = "The servers q2servers.com lists.",
     .line = "pushmenu servers \"+http://q2servers.com/?raw=2\"",
     .needs = "connect"},
    {.page = "multimore",
     .id = "book",
     .text = "browse address book",
     .hint = "The address book, servers.lst and the LAN.",
     .line = "pushmenu servers \"favorites://\" \"file:///servers.lst\" \"broadcast://\"",
     .needs = "connect"},
    {.page = "multimore", .id = "demos", .text = "browse demos", .needs = "playdemo"},
    opens("multimore", "addresses", "address book", "addresses", "adr0"),
    {.page = "multimore",
     .id = "ranked",
     .text = "ranked game",
     .hint = "Be matched with players of your rating. Sign in to your account first.",
     .opens = "ranked",
     .needs = "ranked"},
    back("multimore"),

    // The address book: the servers JOIN A GAME asks besides the LAN and the masters, nine on
    // the page as in the game, the rest on the next.
    book("addresses", "adr0"),
    book("addresses", "adr1"),
    book("addresses", "adr2"),
    book("addresses", "adr3"),
    book("addresses", "adr4"),
    book("addresses", "adr5"),
    book("addresses", "adr6"),
    book("addresses", "adr7"),
    book("addresses", "adr8"),
    opens("addresses", "more", "more...", "moreaddresses"),
    back("addresses"),
    book("moreaddresses", "adr9"),
    book("moreaddresses", "adr10"),
    book("moreaddresses", "adr11"),
    book("moreaddresses", "adr12"),
    book("moreaddresses", "adr13"),
    book("moreaddresses", "adr14"),
    book("moreaddresses", "adr15"),
    back("moreaddresses"),

    // The deathmatch flags.
    flag("falling", "falling damage", 3, true),
    flag("weaponsstay", "weapons stay", 2),
    flag("instant", "instant powerups", 4),
    flag("powerups", "allow powerups", 1, true),
    flag("health", "allow health", 0, true),
    flag("armor", "allow armor", 11, true),
    flag("farthest", "spawn farthest", 9),
    flag("samemap", "same map", 5),
    flag("respawn", "force respawn", 10),
    {.page = "gameflags",
     .id = "teams",
     .text = "teamplay",
     .kind = ItemKind::choice,
     .needs = "dmflags",
     .target = Target::server,
     .choices = kTeams,
     .bit = 6},
    flag("exit", "allow exit", 12),
    flag("infinite", "infinite ammo", 13),
    flag("fixedfov", "fixed FOV", 15),
    flag("quaddrop", "quad drop", 14),
    flag("friendly", "friendly fire", 8, true),
    back("gameflags"),

    // player setup.
    {.page = "setup",
     .id = "name",
     .text = "name",
     .kind = ItemKind::text,
     .needs = "name",
     .target = Target::client},
    // The figure and its skin (menu/figures.hpp), read off the game's files, written to `skin`.
    {.page = "setup", .id = "model", .text = "model", .kind = ItemKind::choice, .needs = "skin"},
    {.page = "setup", .id = "figskin", .text = "skin", .kind = ItemKind::choice, .needs = "skin"},
    spin("setup", "hand", "handedness", kHand),
    // The weapon the figure beside the rows holds (menu/player_view.hpp): the page's own, no
    // setting.
    {.page = "setup", .id = "figweapon", .text = "weapon", .kind = ItemKind::choice},
    spin("setup", "rate", "connect speed", kRate),
    opens("setup", "downloads", "download options", "downloads"),
    back("setup"),

    // options: the game's own settings and three actions, then ours on a page of their own.
    slide("options", "s_volume", "effects volume", 0, 1, 0.1),
    spin("options", "ogg_enable", "CD music", kDisabledEnabled),
    spin("options", "s_loadas8bit", "sound quality", kSoundQuality),
    spin("options", "s_primary", "sound compatibility", kCompatibility),
    {.page = "options", .id = "gap", .kind = ItemKind::label},
    slide("options", "sensitivity", "mouse speed", 1, 11, 0.5),
    toggle("options", "cl_run", "always run"),
    spin("options", "m_pitch", "invert mouse", kInvertMouse),
    toggle("options", "lookspring", "lookspring"),
    toggle("options", "lookstrafe", "lookstrafe"),
    toggle("options", "freelook", "free look"),
    spin("options", "crosshair", "crosshair", kCrosshair),
    toggle("options", "in_joystick", "use joystick"),
    {.page = "options", .id = "gap2", .kind = ItemKind::label},
    opens("options", "keys", "customize controls", "keys", "+forward"),
    {.page = "options", .id = "reset", .text = "reset defaults"},
    {.page = "options",
     .id = "console",
     .text = "go to console",
     .line = "toggleconsole",
     .needs = "toggleconsole",
     .closes = true},
    {.page = "options", .id = "gap3", .kind = ItemKind::label},
    opens("options", "more", "more options...", "moreoptions"),
    back("options"),

    opens("moreoptions", "input", "input setup", "input"),
    opens("moreoptions", "weapons", "weapon bindings", "weapons", "use"),
    opens("moreoptions", "sound", "sound setup", "sound"),
    opens("moreoptions", "effects", "effects setup", "effects"),
    opens("moreoptions", "screen", "screen setup", "screen"),
    {.page = "moreoptions", .id = "screenshots", .text = "screenshots", .needs = "screenshot"},
    opens("moreoptions", "stream", "streaming", "stream", "stream_service"),
    opens("moreoptions", "remix", "CLASSIC REMIX", "remix", "cr_enabled"),
    spin("moreoptions", "ruleset", "ruleset", kRulesets),  // changed only while not on a server
    spin("moreoptions", "cfg_save_auto", "save on exit", kSaveOnExit),
    opens("moreoptions", "server", "server settings", "server"),  // server_page.hpp
    back("moreoptions"),

    // input setup.
    slide("input", "sensitivity", "mouse sens", 0.5, 20, 0.5),
    toggle("input", "m_autosens", "auto sens"),
    toggle("input", "m_filter", "mouse filter"),
    spin("input", "m_pointer", "mouse pointer", kPointers),
    toggle("input", "freelook", "free look"),
    toggle("input", "cl_run", "always run"),
    back("input"),

    // key bindings: the game's own actions in its order, then ours on a page of their own.
    key("keys", "attack", "attack", "+attack"),
    key("keys", "weapnext", "change weapon", "weapnext"),
    key("keys", "forward", "walk forward", "+forward"),
    key("keys", "back_", "backpedal", "+back"),
    key("keys", "turnleft", "turn left", "+left"),
    key("keys", "turnright", "turn right", "+right"),
    key("keys", "speed", "run", "+speed"),
    key("keys", "left", "step left", "+moveleft"),
    key("keys", "right", "step right", "+moveright"),
    key("keys", "strafe", "sidestep", "+strafe"),
    key("keys", "lookup", "look up", "+lookup"),
    key("keys", "lookdown", "look down", "+lookdown"),
    key("keys", "center", "center view", "centerview"),
    key("keys", "mlook", "mouse look", "+mlook"),
    key("keys", "klook", "keyboard look", "+klook"),
    key("keys", "up", "up / jump", "+jump"),  // its jump and swim up: our +jump
    key("keys", "down", "down / crouch", "+movedown"),
    key("keys", "inven", "inventory", "inven"),
    key("keys", "invuse", "use item", "invuse"),
    key("keys", "invdrop", "drop item", "invdrop"),
    key("keys", "invprev", "prev item", "invprev"),
    key("keys", "invnext", "next item", "invnext"),
    key("keys", "help", "help computer", "cmd help"),  // as its default.cfg binds F1
    {.page = "keys", .id = "gap", .kind = ItemKind::label},
    opens("keys", "more", "more keys...", "morekeys"),
    back("keys"),

    key("morekeys", "weapprev", "previous weapon", "weapprev"),
    key("morekeys", "pause", "pause game", "pause"),
    key("morekeys", "score", "scoreboard", "score"),
    key("morekeys", "chat", "chat", "messagemode"),
    back("morekeys"),

    // weapon bindings: `weapon <n>` by the weapon's number key, as every game's number keys are
    // bound (a list falls back: `weapon 7 8 6`); the BFG and the grenades by `use` and their names.
    key("weapons", "blaster", "blaster", "weapon 1"),
    key("weapons", "shotgun", "shotgun", "weapon 2"),
    key("weapons", "sshotgun", "super shotgun", "weapon 3"),
    key("weapons", "machinegun", "machinegun", "weapon 4"),
    key("weapons", "chaingun", "chaingun", "weapon 5"),
    key("weapons", "glauncher", "grenade launcher", "weapon 6"),
    key("weapons", "rlauncher", "rocket launcher", "weapon 7"),
    key("weapons", "hyperblaster", "hyperblaster", "weapon 8"),
    key("weapons", "railgun", "railgun", "weapon 9"),
    key("weapons", "bfg", "bfg10k", "use BFG10K"),
    key("weapons", "grenades", "grenades", "use Grenades"),
    back("weapons"),

    // video: the game's rows (the renderer, the mode, the view's size, brightness, texture quality)
    // and the quality, then ours on a page of their own.
    spin("video", "vid_ref", "driver", kDriver),
    {.page = "video",
     .id = "vid_fullscreen",
     .text = "video mode",
     .kind = ItemKind::choice,
     .needs = "vid_fullscreen",
     .target = Target::client,
     .choices = kWindowed,
     .modes_from = "vid_modelist"},
    slide("video", "viewsize", "screen size", 40, 100, 10),
    slide("video", "vid_gamma", "brightness", 0.5, 1.3, 0.1, true),
    {.page = "video", .id = "gap", .kind = ItemKind::label},
    slide("video", "r_picmip", "texture quality", 0, 3, 1, true),
    {.page = "video",
     .id = "r_quality",
     .text = "quality",
     .kind = ItemKind::choice,
     .hint = "The whole picture at once, from the classic look (0) to every enhancement (10); "
             "lower draws faster. CUSTOM: your own mix of the settings.",
     .needs = "r_quality",
     .target = Target::client,
     .choices = kQualityChoices},
    {.page = "video", .id = "gap2", .kind = ItemKind::label},
    opens("video", "more", "more video...", "morevideo"),
    back("video"),

    spin("morevideo", "cl_adjustfov", "fov scaling", kFovScale),
    toggle("morevideo", "gl_swapinterval", "vertical sync"),
    spin("morevideo", "gl_multisamples", "anti-aliasing", kMsaa),
    toggle("morevideo", "vid_hwgamma", "hardware gamma"),
    spin("morevideo", "r_texturemode", "texture filter", kFilter),
    spin("morevideo", "r_anisotropy", "anisotropic filter", kAniso),
    spin("morevideo", "intensity", "texture intensity", kIntensity),
    opens("morevideo", "weapon", "HELD WEAPON", "weapon", "r_viewmodel"),
    back("morevideo"),

    // sound setup.
    spin("sound", "s_enable", "sound engine", kSoundEngine),
    slide("sound", "s_volume", "sound volume", 0, 1, 0.1),
    slide("sound", "ogg_volume", "music volume", 0, 1, 0.1),
    toggle("sound", "ogg_enable", "enable music"),
    toggle("sound", "s_underwater", "underwater effect"),
    spin("sound", "s_ambient", "ambient sounds", kAmbient),
    spin("sound", "cl_chat_sound", "chat beep", kChatBeep),
    back("sound"),

    // effects setup.
    spin("effects", "gl_dynamic", "dynamic lighting", kDynamic),
    spin("effects", "gl_shadows", "ground shadows", kShadows),
    toggle("effects", "v_blend", "screen blending"),
    back("effects"),

    // screen setup.
    slide("screen", "viewsize", "screen size", 40, 100, 10),
    spin("screen", "scr_demobar", "demo bar", kDemoBar),
    slide("screen", "con_alpha", "console opacity", 0, 1, 0.1),
    spin("screen", "scr_scale", "HUD scale", kScale),
    spin("screen", "con_scale", "console scale", kScale),
    spin("screen", "ui_scale", "menu scale", kScale),
    opens("screen", "crosshair", "crosshair setup...", "crosshair"),
    back("screen"),

    spin("crosshair", "crosshair", "crosshair type", kCrosshair),
    spin("crosshair", kCrosshairStyleRow, "crosshair style", kCrosshairStylesLower),
    spin("crosshair", "ch_scale", "crosshair scale", kChScale),
    toggle("crosshair", "ch_health", "color by health"),
    slide("crosshair", "ch_red", "red channel", 0, 1, 0.1),
    slide("crosshair", "ch_green", "green channel", 0, 1, 0.1),
    slide("crosshair", "ch_blue", "blue channel", 0, 1, 0.1),
    slide("crosshair", "ch_alpha", "alpha channel", 0, 1, 0.1),
    back("crosshair"),

    // download options: the game's own rows under its title, then ours on a page of their own.
    {.page = "downloads", .id = "title", .text = "Download Options", .kind = ItemKind::label},
    {.page = "downloads", .id = "gap", .kind = ItemKind::label},
    toggle("downloads", "allow_download", "allow downloading"),
    {.page = "downloads", .id = "gap2", .kind = ItemKind::label},
    toggle("downloads", "allow_download_maps", "maps"),
    toggle("downloads", "allow_download_players", "player models/skins"),
    toggle("downloads", "allow_download_models", "models"),
    toggle("downloads", "allow_download_sounds", "sounds"),
    {.page = "downloads", .id = "gap3", .kind = ItemKind::label},
    opens("downloads", "more", "more...", "moredownloads"),
    back("downloads"),

    toggle("moredownloads", "allow_download_textures", "textures"),
    toggle("moredownloads", "allow_download_pics", "pics"),
    toggle("moredownloads", "cl_http", "HTTP downloads"),
    back("moredownloads"),

    // The in-game page ESCAPE opens in a level.
    {.page = "game",
     .id = "q2servers",
     .text = "browse q2servers.com",
     .hint = "The servers q2servers.com lists.",
     .line = "pushmenu servers \"+http://q2servers.com/?raw=2\"",
     .needs = "connect"},
    {.page = "game",
     .id = "book",
     .text = "browse address book",
     .hint = "The address book, servers.lst and the LAN.",
     .line = "pushmenu servers \"favorites://\" \"file:///servers.lst\" \"broadcast://\"",
     .needs = "connect"},
    {.page = "game", .id = "join", .text = "browse servers", .needs = "connect"},
    {.page = "game", .id = "demos", .text = "browse demos", .needs = "playdemo"},
    opens("game", "single", "single player", "single"),
    opens("game", "options", "options", "options"),
    {.page = "game",
     .id = "disconnect",
     .text = "disconnect",
     .line = "disconnect",
     .needs = "disconnect",
     .closes = true},
    {.page = "game", .id = "quit", .text = "quit", .line = "quit", .needs = "quit"},
    spin("remix", "cr_enabled", "remix", kRemixOnOff),
    spin("remix", "cr_expansions", "mission packs", kRemixOnOff),
    spin("remix", "cr_items", "items", kRemixItems),
    spin("remix", "cr_grapple", "grapple", kRemixFlag),
    spin("remix", "cr_techs", "techs", kRemixFlag),
    spin("remix", "cr_monsters", "monsters", kRemixMonsters),
    spin("remix", "cr_monsters_match", "monsters' strength", kRemixMatch),
    spin("remix", "cr_player", "player figures", kRemixMoves),
    spin("remix", "cr_player_collision", "player boxes", kRemixMoves),
    spin("remix", "cr_physics", "movement", kRemixMoves),
    spin("remix", "cr_sounds", "sounds", kRemixSounds),
    spin("remix", "cr_announcer", "announcer", kRemixVoice),
    spin("remix", "cr_awards", "awards", kRemixVoice),
    spin("remix", "cr_hurt", "hurt", kRemixVoice),
    spin("remix", "cr_hitsound", "hit sound", kRemixVoice),
    spin("remix", "cr_menu", "menu", kRemixMenus),
    spin("remix", "cr_crosshair", "crosshair", kRemixMoves),
    spin("remix", "cr_over_mods", "over mods", kRemixOnOff),
    slide("remix", "cr_items_strong_min", "strong at least", 0, 8, 1),
    slide("remix", "cr_items_strong_share", "strong at most", 0, 1, 0.1),
    slide("remix", "cr_items_strong_same", "same strong", 0, 8, 1),
    slide("remix", "cr_items_weak_same", "same weak", 0, 16, 1),
    slide("remix", "cr_items_pool_radius", "gather within", 0, 512, 32),
    back("remix"),
};

constexpr PageTitle kQ2Pages[] = {
    {"main", ""},
    {"single", "Game"},
    {"multi", "Multiplayer"},
    {"multimore", "More Multiplayer"},
    {"credits", ""},
    {"films", "Films"},
    {"film", "Film"},
    {"addresses", "Address Book"},
    {"host", "Start Server"},
    {"hostmore", "More Server Options"},
    {"moreaddresses", "More Addresses"},
    {"gameflags", "Deathmatch Flags"},
    {"setup", "Player Setup"},
    {"ranked", "RANKED GAME"},
    {"options", "Options"},
    {"moreoptions", "More Options"},
    {"input", "Input Setup"},
    {"keys", "Key Bindings"},
    {"morekeys", "More Key Bindings"},
    {"weapons", "Weapon Bindings"},
    {"video", "Video"},
    {"morevideo", "More Video"},
    {"weapon", "HELD WEAPON"},
    {"sound", "Sound Setup"},
    {"effects", "Effects Setup"},
    {"railtrail", "Railgun Trail Setup"},
    {"screen", "Screen Setup"},
    {"crosshair", "Crosshair Setup"},
    {"downloads", "Download Options"},
    {"moredownloads", "More Download Options"},
    {"remix", "CLASSIC REMIX"},
    {"server", "Server Settings"},
    {"stream", "Streaming"},
    {"help", "HELP"},
    {"quit", "QUIT"},
    {"newgame", "NEW GAME"},
    {"game", ""},
};

// The pages Quake II's rows above replace whole, and START SERVER (built from Quake's rows
// below); every other page keeps Quake's rows.
bool own_page(std::string_view page) {
  if (page == "host") return true;
  for (const Entry& e : kQ2)
    if (e.page == page) return true;
  return false;
}

// START SERVER: Quake's rows the game had, in its order and words, the flags page, BEGIN; the
// rest of Quake's (skill, bots, lobby, password, pure, listed, the server program) on the page
// under it, which START writes too. Episode and level are Quake's own, teamplay is a flag here.
struct HostRow {
  std::string_view id, text, page = "host";
};
constexpr HostRow kHostRows[] = {
    {"map", "initial map"},
    {"deathmatch", "rules"},
    {"timelimit", "time limit"},
    {"fraglimit", "frag limit"},
    {"maxclients", "max players"},
    {"sv_hostname", "hostname"},
    {"dmflags", ""},
    {"start", "begin"},
    {"more", ""},
    {"back", ""},
    {"skill", "skill", "hostmore"},
    {"cl_bots", "bots", "hostmore"},
    {"sv_lobby", "lobby", "hostmore"},
    {"sv_password", "password", "hostmore"},
    {"sv_pure", "pure server", "hostmore"},
    {"sv_public", "listed", "hostmore"},
    {"server", "server", "hostmore"},
    {"stop", "stop your server", "hostmore"},
    {"back", "", "hostmore"},
};

void add_host_rows(std::vector<Entry>& out) {
  for (const HostRow& r : kHostRows) {
    if (r.id == "dmflags") {
      out.push_back(opens("host", "dmflags", "deathmatch flags", "gameflags", "dmflags"));
    } else if (r.id == "more") {
      out.push_back(opens("host", "more", "more...", "hostmore"));
    } else if (r.id == "back") {
      out.push_back(back(r.page));
    } else {
      for (const Entry& e : entries())
        if (e.page == "host" && e.id == r.id) {
          Entry row = e;
          row.page = r.page;
          row.text = r.text;
          out.push_back(row);
        }
    }
  }
}

// LOAD: the autosave a level start writes, a gap, then the fifteen a player saves to; SAVE: those
// fifteen.
constexpr std::string_view kQ2Load[] = {"save0",  "",       "save1",  "save2",  "save3", "save4",
                                        "save5",  "save6",  "save7",  "save8",  "save9", "save10",
                                        "save11", "save12", "save13", "save14", "save15"};
constexpr std::span<const std::string_view> kQ2Save = std::span(kQ2Load).subspan(2);
// Quake II's menu sounds: the focus moved, a row changed, a page opened, a page closed.
constexpr MenuSoundNames kQ2Sounds{.move = "misc/menu1.wav",
                                   .change = "misc/menu3.wav",
                                   .enter = "misc/menu2.wav",
                                   .back = "misc/menu3.wav",
                                   .blocked = {}};

}  // namespace

int q2_dmflags(const ge::ui::Page& page) {
  int flags = 0;
  for (const Entry& e : kQ2) {
    const ge::ui::Item* it = e.page == "gameflags" && e.bit >= 0 ? page.find(e.id) : nullptr;
    if (it == nullptr) continue;
    if (e.kind == ItemKind::choice) {
      if (it->choice >= 0 && static_cast<size_t>(it->choice) < e.choices.size())
        flags |= std::atoi(std::string(e.choices[static_cast<size_t>(it->choice)].value).c_str())
                 << e.bit;
    } else if (it->on != e.inverted) {
      flags |= 1 << e.bit;
    }
  }
  return flags;
}

const MenuTable& q2_menu() {
  static const std::vector<Entry> rows = [] {
    std::vector<Entry> out(std::begin(kQ2), std::end(kQ2));
    add_host_rows(out);
    for (const Entry& e : entries())
      if (!own_page(e.page)) out.push_back(e);
    return out;
  }();
  static const MenuTable table{.pages = kQ2Pages,
                               .entries = rows,
                               .empty_slot = "<EMPTY>",
                               .in_level = "game",
                               .script = "q2pro.menu",
                               .load_slots = kQ2Load,
                               .save_slots = kQ2Save,
                               .game = "q2",
                               .own_figures = true,
                               .lower_words = true,
                               .look = &q2_look(),
                               .fill = q2_fill,
                               .modern = &q2_modern_parts(),
                               .sounds = &kQ2Sounds};
  return table;
}

}  // namespace shooters_edge::menu
