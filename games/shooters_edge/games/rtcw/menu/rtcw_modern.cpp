// Return to Castle Wolfenstein's part of the modern menu (menu/modern/modern_menu.hpp): the rows
// and keys only it has, the pages of its own menu that stay, and the shared rows it has no use for.
// The page a match is started from is its own page's rows (rtcw_host_page.hpp) under the shared
// menu's names, in the shared menu's order.
//
// ge:summary Return to Castle Wolfenstein's own rows, host page and keys in the modern menu
// ge:keywords modern-menu menu_modern modern-parts rtcw weaponbank keep-pages host-page
// ge:skill ui console
// ge:test tests/rtcw_menu_modern_test.cpp
#include <algorithm>
#include <cstddef>
#include <deque>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shooters_edge/games/rtcw/menu/rtcw_host_page.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_menu.hpp"
#include "shooters_edge/menu/crosshair_preview.hpp"
#include "shooters_edge/menu/modern/modern_menu.hpp"
#include "shooters_edge/menu/modern/modern_parts.hpp"
#include "shooters_edge/menu/modern/modern_rows.hpp"

namespace shooters_edge::menu {

namespace {

using namespace modern;  // the rows' spellings

constexpr Choice kSkills[] = {{"Don't hurt me", "1"}, {"Bring'em on", "2"}, {"I am Death", "3"}};
constexpr Choice kPickUp[] = {{"Walk Over", "1"}, {"Use Key", "0"}};
constexpr Choice kSwitch[] = {{"Never", "0"},  {"If Better", "3"},     {"Always", "1"},
                              {"If New", "2"}, {"New or Better", "4"}, {"New and Better", "5"}};
constexpr Choice kWheelZoom[] = {{"Off", "0"}, {"On", "1"}, {"Reversed", "2"}};
constexpr Choice kLanguages[] = {
    {"English", "0"}, {"French", "1"}, {"German", "2"}, {"Italian", "3"}, {"Spanish", "4"}};
constexpr Choice kSidePage[] = {{"Opens Itself", "1"}, {"By Its Key", "0"}};
constexpr Choice kRulesets[] = {{"None", "default"}, {"Competition", "competition"}};
constexpr Choice kGlow[] = {{"Off", "0"}, {"Near", "1"}, {"Always", "2"}};
constexpr Choice kChatLines[] = {{"Off", "0"}, {"2", "2"}, {"4", "4"}, {"6", "6"}, {"8", "8"}};
// The graph is the game's own; the sign for a poor line is every game's.
constexpr Choice kConnection[] = {{"Off", "cg_lagometer 0;scr_netgraph 0"},
                                  {"If Poor", "cg_lagometer 0;scr_netgraph 2"},
                                  {"Always", "cg_lagometer 1;scr_netgraph 0"}};
constexpr Choice kMates[] = {{"Off", "0"}, {"Names", "1"}, {"With Places", "2"}};
constexpr Choice kHints[] = {
    {"Off", "0"}, {"Size Pulse", "1"}, {"Strobe", "2"}, {"Fade", "3"}, {"Solid", "4"}};
constexpr Choice kSteadiness[] = {{"Off", "0"}, {"With a Scope", "1"}, {"Always", "2"}};
constexpr Choice kFinds[] = {{"Off", "0"}, {"Looked At", "1"}, {"Always", "2"}};
constexpr Choice kChat[] = {{"All", "0"}, {"Team Only", "1"}};
constexpr Choice kNotOff[] = {{"Off", "1"}, {"On", "0"}};  // a setting that takes away
constexpr Choice kCalls[] = {{"Off", "cg_noVoiceChats 1;cg_noVoiceText 1"},
                             {"Sound", "cg_noVoiceChats 0;cg_noVoiceText 1"},
                             {"Text", "cg_noVoiceChats 1;cg_noVoiceText 0"},
                             {"Sound and Text", "cg_noVoiceChats 0;cg_noVoiceText 0"}};
constexpr Choice kSayKeys[] = {{"Letters", "0"}, {"Numbers", "1"}};
// The game's own marks are ten; the ones every game shares follow them.
constexpr int kOwnMarks = 10;
constexpr int kStandIn = 4;  // the own mark set under a shared one, for where that is not drawn
constexpr std::string_view kSharedMarks[] = {"Dot",     "Open Cross",  "Cross and Dot", "T",
                                             "Ring",    "Broken Ring", "Side Arcs",     "Chevron",
                                             "Needles", "Horizon"};

constexpr std::string_view kSkillPage = "campaign";

constexpr ModernRow kRows[] = {
    // Its campaign has no episodes: the difficulty, in the game's own words.
    {door("single", "new", "New Game", kSkillPage, "The campaign from its start.", "newgame"), {}},
    {order("single", "intro", "Intro Film", "cinematic wolfintro.RoQ", "cinematic",
           "The film the game opens with."),
     "save"},
    {order(kSkillPage, "easy", "Don't hurt me.", "g_gameskill 1; newgame", "newgame",
           "The enemies hit less hard and see less well."),
     {}},
    {order(kSkillPage, "normal", "Bring'em on!", "g_gameskill 2; newgame", "newgame",
           "The enemies fight as they were trained to."),
     {}},
    {order(kSkillPage, "hard", "I am Death incarnate!", "g_gameskill 3; newgame", "newgame",
           "The enemies hit hard and miss little."),
     {}},
    {leave(kSkillPage), {}},

    {order("game", "sides", "Team / Class", "openlimbomenu", "openlimbomenu",
           "Pick your side, your class and your weapon."),
     "back"},
    {door("game", "vote", "Vote", "vote", "Ask the players for a map, a kick or a restart."),
     "sides"},
    {door("multi", "host", "Host", kRtcwModernHostPage, "Start a match on this computer.",
          "hostdedicated"),
     {}},

    {pick("play", "cg_autoswitch", "Switch on Pickup", kSwitch,
          "Which weapons come into your hands as you pick them up."),
     "head_weapon"},
    {toggle("play", "cg_autoReload", "Auto Reload",
            "An empty weapon reloads without the reload key, in a match."),
     "cg_autoswitch"},
    {pick("play", "cg_autoactivate", "Pick Up Items", kPickUp,
          "By walking over them, or only with the Activate key."),
     "cg_autoReload"},
    {advanced(pick("play", "cg_useWeapsForZoom", "Weapon Keys Zoom", kWheelZoom,
                   "Next and Previous weapon zoom while you look through a scope.")),
     "cg_autoactivate"},
    {offer("play", "g_gameskill", "Difficulty", kSkills,
           "How hard the campaign is, from the next new game on."),
     "head_rules"},
    {pick("play", "ruleset", "Ruleset", kRulesets,
          "A league's rules. Changed only while you are on no server."),
     {}},
    {advanced(pick("play", "cg_popupLimboMenu", "Team Page", kSidePage,
                   "The page to pick a side and a class, as you join or wait to come back.")),
     "ruleset"},
    {pick("play", "cl_language", "Language", kLanguages,
          "What the menus and a match are told in, where the game's files have it."),
     "head_menu"},

    {advanced(pick("effects", "cg_coronas", "Lamp Glow", kGlow,
                   "The glow round a lamp you look towards.")),
     "explosions"},
    {advanced(toggle("effects", "cg_wolfparticles", "Particles",
                     "Smoke, fire, dust, splashes and falling snow.")),
     "cg_coronas"},

    {also(percent("hud", "cg_hudAlpha", "Opacity", 0, 1, 0.05, "How solid the status bar is."),
          "transparent alpha"),
     "scr_draw2d"},
    {also(pick("hud", "cg_drawTimer", "Clock", kOffOn,
               "The level's time, or what a match has left."),
          "timer"),
     "cg_hudAlpha"},
    {also(pairs("hud", "connection", "Connection", "cg_lagometer", kConnection,
                "Always: a graph of your ping and what got lost. If Poor: a sign, only then."),
          "netgraph lagometer ping loss"),
     "cg_drawTimer"},
    {also(pick("hud", "cg_drawNotifyText", "Kill Feed", kOffOn,
               "What happens in a match, told at the top of the screen."),
          "frags obituaries notify"),
     "connection"},
    {also(offer("hud", "cg_teamChatHeight", "Chat Lines", kChatLines,
                "How many lines of chat stand on the screen in a match."),
          "messages"),
     "cg_drawNotifyText"},
    {also(pick("hud", "cg_drawTeamOverlay", "Teammates", kMates,
               "Your side's players and their health, and where each of them is."),
          "team overlay"),
     "cg_teamChatHeight"},
    {pick("hud", "cg_drawCrosshairNames", "Player Names", kOffOn,
          "The name of whoever you aim at, in a match."),
     "cg_drawTeamOverlay"},
    {pick("hud", "cg_drawCompass", "Compass", kOffOn, "Which way you look, in a match."),
     "cg_drawCrosshairNames"},
    {also(pick("hud", "cg_cursorHints", "Hints", kHints,
               "The sign for what you look at: a door, a ladder, an item."),
          "cursor"),
     "cg_drawCompass"},
    {advanced(pick("hud", "cg_drawSpreadScale", "Aim Steadiness", kSteadiness,
                   "The bar that shows how steady your aim is.")),
     "cg_cursorHints"},
    {advanced(pick("hud", "cg_drawCrosshairPickups", "Glowing Items", kFinds,
                   "Items you can take brighten as you look at them from near by.")),
     "cg_drawSpreadScale"},
    {advanced(pick("hud", "cg_drawIcons", "Status Bar Icons", kOffOn,
                   "The pictures beside the status bar's numbers.")),
     "cg_drawCrosshairPickups"},
    {advanced(pick("hud", "cg_descriptiveText", "Watching Help", kOffOn,
                   "The keys to press, told while you watch a match.")),
     "cg_drawIcons"},

    {toggle("crosshair", "cg_crosshairHealth", "Colour by Health", "It turns red as you are hurt."),
     "crosshair_color"},

    {toggle("online", "cl_allowdownload", "Downloads", "Maps you lack, from the server."), "rate"},
    {pick("online", "cg_teamChatsOnly", "Show Chat", kChat, "Whose lines and calls you get."),
     "cl_allowdownload"},
    {pairs("online", "calls", "Voice Calls", "cg_noVoiceChats", kCalls,
           "What the players call out: heard, written, or both."),
     "cg_teamChatsOnly"},
    {advanced(pick("online", "cg_noTaunt", "Taunts", kNotOff, "Taunts and praise called out.")),
     "calls"},
    {advanced(pick("online", "cg_quickMessageAlt", "Quick Chat Keys", kSayKeys,
                   "How you pick from the list of things to say.")),
     "cg_noTaunt"},
    {advanced(pick("online", "cg_nopredict", "Prediction", kNotOff,
                   "Your own steps shown at once, before the server answers.")),
     "cl_anonymous"},
};

// Its soldiers are dressed by side and class; its status bar is its own; one renderer drew it; it
// has no lava, no teleporters with another side and no heat over them. The rows tried in a level
// that changed nothing there: how large the status bar is and how far from the edges, its parts
// moved, where the weapon is held and by which hands, your own body, the tint when hurt (the game
// draws its own), the dull sound under water, and where maps are downloaded from.
constexpr std::pair<std::string_view, std::string_view> kUseless[] = {
    {"setup",
     "topcolor bottomcolor qwskin r_player_model hud_names_short enemyskin teamskin figweapon "
     "menu_advanced"},
    {"video", "vid_ref"},
    {"effects", "lava teleports r_powerups r_heathaze"},
    {"play",
     "cl_quickweapon cl_weapongroups v_stride r_fullbrightskins r_viewmodel_center "
     "r_viewmodel_hands v_blend v_body"},
    {"hud",
     "hud_style hud_alpha hud_vitals hud_guns_all hud_guns scr_clock scr_netgraph "
     "hud_fragfeed_lines chatlines hud_scale hud_margin edit"},
    {"audio", "s_underwater"},
    {"online", "cl_http msg_filter cl_predict scr_allowsnap"},
    {"keys", "+use"},
};

constexpr PageTitle kKeep[] = {{kSkillPage, "New Game"}, {kRtcwModernHostPage, "Host"},
                               {"vote", "Vote"},         {"server", "Server"},
                               {"stream", "Streaming"},  {"quit", "Quit"}};

// Its own menu's keys under the shared headings, one after another between bars; the names are that
// menu's own (rtcw_menu.cpp) but for a few, said shorter or as the shared menu says them.
struct KeysUnder {
  std::string_view heading, commands;
};
constexpr KeysUnder kKeys[] = {
    {"Movement", "+sprint|+leanleft|+leanright|+kick"},
    {"Weapons",
     "weapalt|+reload|weaplastused|weapon 1|weapon 2|weapon 3|weapon 4|weapon 5|weapon 6|weapon 7|"
     "weapon 8|weaponbank 9|weaponbank 10|weapnextinbank|weapprevinbank|+dropweapon"},
    {"Items", "+activate|+useitem|itemnext|itemprev|notebook|kill"},
    {"View", "+zoom|zoomin|zoomout"},
    {"Chat", "mp_QuickMessage"},
    {"Match", "OpenLimboMenu"},
    {"Saves", "savegame quicksave|loadgame quicksave"}};
constexpr std::pair<std::string_view, std::string_view> kSaid[] = {
    {"weaplastused", "Last"},
    {"weapnextinbank", "Next in Bank"},
    {"weapprevinbank", "Previous in Bank"},
    {"+dropweapon", "Drop"},
    {"mp_QuickMessage", "Quick Chat"},
    {"OpenLimboMenu", "Team / Class"}};

// The rows of the page a match is started from in the shared menu's order, by its names; the ones
// not named here come after them.
struct HostName {
  std::string_view id, text;
  bool advanced = false;
};
constexpr HostName kHostNames[] = {{"g_gametype", "Mode"},
                                   {"map", "Map"},
                                   {"sv_maxclients", "Players"},
                                   {"bot_minplayers", "Bots"},
                                   {"g_spSkill", "Bot Skill"},
                                   {"g_userTimeLimit", "Time Limit"},
                                   {"g_userAxisRespawnTime", "Axis Respawn"},
                                   {"g_userAlliedRespawnTime", "Allied Respawn"},
                                   {"g_maxlives", "Lives"},
                                   {"g_teamForceBalance", "Even Teams"},
                                   {"g_voteFlags", "Voting", true},
                                   {"g_friendlyFire", "Friendly Fire"},
                                   {"sv_hostname", "Name"},
                                   {"sv_password", "Password"},
                                   {"start", "Start"},
                                   {"back", "Back"}};

void each(std::string_view list, char between, const auto& took) {
  while (!list.empty()) {
    const size_t end = std::min(list.find(between), list.size());
    took(list.substr(0, end));
    list.remove_prefix(std::min(end + 1, list.size()));
  }
}

struct Parts {
  std::deque<std::string> words;           // the host rows' values in the shared menu's letters
  std::deque<std::vector<Choice>> values;  // which these are views into
  std::vector<ModernRow> rows{std::begin(kRows), std::end(kRows)};
  std::vector<std::string_view> without;
  std::vector<Control> keys;

  void bind() {
    const std::span<const Control> theirs = rtcw_keys();
    for (const KeysUnder& k : kKeys)
      each(k.commands, '|', [&](std::string_view command) {
        const auto said = std::ranges::find(kSaid, command, [](const auto& s) { return s.first; });
        const auto own = std::ranges::find(theirs, command, &Control::command);
        keys.push_back({command,
                        said != std::end(kSaid) ? said->second
                        : own != theirs.end()   ? own->text
                                                : command,
                        k.heading});
      });
  }

  // The crosshair's row: A to J for the game's own marks, then the shared ones by name.
  void marks() {
    std::vector<Choice>& list = values.emplace_back();
    list.push_back({"Off", "cg_drawCrosshair 0"});
    const auto add = [&](std::string name, int shared, int own) {
      const std::string sets = "r_crosshair " + std::to_string(shared) + ";cg_drawCrosshair ";
      list.push_back(
          {words.emplace_back(std::move(name)), words.emplace_back(sets + std::to_string(own))});
    };
    for (int i = 0; i < kOwnMarks; ++i) add(std::string(1, char('A' + i)), 0, i + 1);
    for (int i = 0; i < int(std::size(kSharedMarks)); ++i)
      add(std::string(kSharedMarks[i]), i + 1, kStandIn);
    rows.push_back({pairs("crosshair", kCrosshairStyleRow, "Style", "cg_drawCrosshair", list,
                          "The game's own ten marks, A to J, or one drawn sharp on your screen."),
                    {}});
  }
  void useless() {
    for (const auto& left : kUseless) {
      const std::string page = std::string(left.first) + "/";
      each(left.second, ' ', [&](std::string_view id) {
        without.push_back(words.emplace_back(page + std::string(id)));
      });
    }
  }

  std::string_view say(std::string_view text) {
    // A row that says "Players" and "Bots" needs no such word in its value.
    constexpr std::string_view kPlayers = " Players";
    std::string said = text == "YES" ? "On" : text == "NO" ? "Off" : title_words(text);
    if (said.ends_with(kPlayers)) said.resize(said.size() - kPlayers.size());
    return words.emplace_back(std::move(said));
  }
  Parts() {
    marks();
    useless();
    bind();
    for (const HostName& name : kHostNames) {
      const auto own = std::ranges::find(rtcw_host_rows(), name.id, &Entry::id);
      if (own == rtcw_host_rows().end()) continue;
      Entry e = *own;
      e.page = kRtcwModernHostPage;
      e.text = name.text;
      e.advanced = name.advanced;
      std::vector<Choice>& choices = values.emplace_back(e.choices.begin(), e.choices.end());
      for (Choice& c : choices) c.text = say(c.text);
      e.choices = choices;
      if (!e.starts.empty()) e.starts = say(e.starts);
      rows.push_back({e, {}});
    }
  }
};

}  // namespace

const ModernParts& rtcw_modern_parts() {
  static const Parts own;
  static const ModernParts parts{
      .rows = own.rows, .without = own.without, .keep = kKeep, .keys = own.keys};
  return parts;
}

}  // namespace shooters_edge::menu
