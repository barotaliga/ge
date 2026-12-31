// LAB `se-rtcw-menu`: RETURN TO CASTLE WOLFENSTEIN'S MENU PAGES IN ITS OWN LOOK
// (menu/rtcw_look.hpp, menu/rtcw_menu.hpp), one picture a page: the root with a row in focus, the
// strip ESCAPE opens in a level, a page of keys with its tabs, pages of settings, saves, a page
// over a level, OPTIONS > STREAMING, and the server list over servers on a simulated network, all
// shown and then filtered.
//
// `--language` tells them all in one of the packs' languages, and adds a match's page of sides and
// its list of things to say, which the packs lay out themselves.
//
// `--content` is the game's base folder (its .pk3 files): the letters and pictures are the packs',
// so it has no smoke run. `--t` is the moment drawn (the sliding bands and the flames).
//
// ge:summary Lab: Return to Castle Wolfenstein's menu pages drawn in the packs' own pictures
// ge:keywords lab se-rtcw-menu language match-pages rtcw menu
// ge:keywords own-look root strip controls options saves server-browser filters streaming
// ge:skill labs ui
// ge:test tests/rtcw_look_test.cpp
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "broadcast/broadcast_cfg.hpp"
#include "gen3/menu_show.hpp"
#include "lab/lab.hpp"
#include "net/sim_network.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_language.hpp"
#include "shooters_edge/games/rtcw/labs/rtcw_lab_files.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_look.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_match_pages.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_menu.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_list.hpp"
#include "shooters_edge/menu/stream_page.hpp"
#include "ui/raster.hpp"

namespace {

namespace lab = ge::lab;
namespace menu = shooters_edge::menu;
namespace ui = ge::ui;

struct Scene {
  const char* id;
  const char* title;
  const char* look_for;
  std::vector<const char*> pages;  // opened in turn from the root
  const char* focus;
  bool in_level;
};

const Scene kScenes[] = {
    {"root",
     "THE MAIN MENU",
     "one line of words round the emblem, OPTIONS lit",
     {},
     "options",
     false},
    {"level", "ESCAPE IN A LEVEL", "a strip of words over the game", {"game"}, "load", true},
    {"controls",
     "CONTROLS: LOOK",
     "four tabs on the strip, a key a row",
     {"controls"},
     "c2",
     false},
    {"shoot", "CONTROLS: SHOOT", "the weapons' keys", {"controls_shoot"}, "c21", false},
    {"options", "OPTIONS", "sliders and switches past one line", {"options"}, "sensitivity", false},
    {"options-hint",
     "OPTIONS, A LONG HINT",
     "SAVE ON EXIT lit, its hint whole on two lines at the foot",
     {"options"},
     "cfg_save_auto",
     false},
    {"view",
     "VIEW OPTIONS",
     "the crosshair's and status bar's rows",
     {"view"},
     "cg_hudAlpha",
     false},
    {"load", "LOAD GAME", "the saves, the empty ones dim", {"load"}, "", false},
    {"options-level",
     "OPTIONS OVER A LEVEL",
     "the window on the game",
     {"game", "options"},
     "volume",
     true},
    {"leave", "EXIT", "two ways out and BACK", {"game", "leave"}, "disconnect", true},
};

void shoot(lab::Lab& l, const Scene& s, const ui::DrawList& list, const menu::OwnLookFrame& frame) {
  ui::Image out = ui::make_image(frame.width, frame.height, {0, 0, 0, 1});
  ui::render(list, out);
  lab::Picture shown;
  shown.width = out.width;
  shown.height = out.height;
  shown.rgba = std::move(out.rgba);
  l.shot({s.id,
          s.title,
          "The page in the packs' own letters and pictures.",
          s.look_for,
          {{"t", l.arg("t")}, {"language", l.arg("language")}}},
         shown, lab::Det::measured);
}

// The pages the multiplayer packs lay out: the sides, the arms of a class, the things to say.
void match_pages(lab::Lab& l, const menu::RtcwLookArt& art, const menu::OwnLookFrame& frame,
                 const ge::gen3::ScriptOpen& open) {
  namespace hud = shooters_edge::hud;
  menu::RtcwMatchPages pages({});
  if (!pages.read(hud::rtcw_page_open(open), nullptr)) return;
  auto texts = std::make_shared<hud::RtcwMatchTexts>();
  texts->spawns = {"Forward Bunker", "Beach"};
  pages.tell(texts, {});
  const Scene kSides{"sides", "PICK A SIDE", "the goals, sides and buttons", {}, "", true};
  const Scene kSay{"say", "THINGS TO SAY", "a list by number", {}, "", true};
  for (const Scene* s : {&kSides, &kSay}) {
    if (s == &kSides)
      pages.open_sides(hud::kRtcwAxis);
    else
      pages.open_messages(menu::kRtcwSayListByNumber);
    pages.advance(0);
    std::vector<ge::gen3::MenuPiece> pieces;
    pages.draw(pieces);
    ui::DrawList list;
    list.begin(frame.width, frame.height);
    ge::gen3::ScreenField field;
    field.wide = float(frame.width);
    field.high = float(frame.height);
    ge::gen3::draw_menu_pieces(list, art.book, pages.fonts(), pieces, field);
    shoot(l, *s, list, frame);
  }
}

// JOIN A GAME over five servers of a simulated LAN, as it opens and with two filters on.
void server_list(lab::Lab& l, const menu::RtcwLookArt& art, const menu::OwnLookFrame& frame) {
  namespace gn = ge::net;
  constexpr uint16_t kPort = 27960;
  constexpr const char* kServers[] = {
      "\\sv_hostname\\The Beach\\mapname\\mp_beach\\g_gametype\\5\\sv_maxclients\\20"
      "\\g_friendlyFire\\1\\g_maxlives\\0\\g_antilag\\1\n12 40 \"Emil\"\n3 55 \"Joe\"\n",
      "\\sv_hostname\\One Life Only\\mapname\\mp_village\\g_gametype\\6\\sv_maxclients\\16"
      "\\g_friendlyFire\\1\\g_maxlives\\1\\g_antilag\\1\n0 35 \"Hans\"\n",
      "\\sv_hostname\\Friday Night\\mapname\\mp_depot\\g_gametype\\7\\sv_maxclients\\32"
      "\\g_friendlyFire\\0\\g_maxlives\\0\\g_antilag\\0\n",
      "\\sv_hostname\\Cup Finals\\mapname\\mp_base\\g_gametype\\6\\sv_maxclients\\12"
      "\\g_friendlyFire\\1\\g_maxlives\\0\\g_antilag\\1\\tourney\\1\n",
      "\\sv_hostname\\Castle Keep\\mapname\\mp_castle\\g_gametype\\5\\sv_maxclients\\20"
      "\\g_friendlyFire\\0\\g_maxlives\\0\\g_antilag\\1\n"};
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport ours, theirs[std::size(kServers)];
  gn::open_sim_transport(ours, net, gn::sim_address(1, kPort));
  for (size_t i = 0; i < std::size(kServers); ++i)
    gn::open_sim_transport(theirs[i], net, gn::sim_address(uint32_t(5 + i), kPort));
  ge::console::Console con;
  menu::ServersPage page;
  page.attach(con);
  shooters_edge::net::add_rtcw_list_cvars(con.cvars());
  page.game.query = shooters_edge::net::rtcw_query();
  page.game.filters = shooters_edge::net::rtcw_list_filters();
  page.game.list_net = &ours;
  page.game.lan_first = kPort;
  page.game.lan_last = kPort;
  page.open();
  int64_t now = page.clock_us();
  for (int i = 0; i < 60; ++i) {
    now += 16000;
    gn::sim_advance(net, now);
    uint8_t in[256];
    gn::Address from;
    for (size_t k = 0; k < std::size(kServers); ++k)
      while (gn::transport_receive(theirs[k], in, sizeof in, from, now) >= 0) {
        const std::string answer = std::string(4, '\xff') + "statusResponse\n" + kServers[k];
        gn::transport_send(theirs[k], from, reinterpret_cast<const uint8_t*>(answer.data()),
                           answer.size(), now);
      }
    page.frame(0.016);
  }
  const Scene kAll{"servers", "JOIN A GAME", "five servers, the four filters open", {}, "", false};
  const Scene kSome{"servers-filtered",
                    "JOIN A GAME, FILTERED",
                    "no limited lives, no tournament: three servers",
                    {},
                    "",
                    false};
  for (const Scene* s : {&kAll, &kSome}) {
    if (s == &kSome) con.execute("ui_browserShowMaxlives 0; ui_browserShowTourney 0");
    page.frame(0.016);
    ui::DrawList list;
    list.begin(frame.width, frame.height);
    menu::rtcw_look().servers(&art, list, page, frame);
    shoot(l, *s, list, frame);
  }
}

// OPTIONS > STREAMING, before a stream and while one is live (no stream is sent: the lab says what
// the window would).
void stream_page(lab::Lab& l, const menu::RtcwLookArt& art, const menu::OwnLookFrame& frame) {
  using State = menu::StreamView::State;
  ge::console::Console con;
  ge::broadcast::StreamSettings settings;
  ge::broadcast::add_stream_cvars(con, &settings);
  menu::StreamPage page;
  menu::StreamView now{.key_kept = true, .says = "The key is kept on this computer."};
  page.set_desk({.view = [&now] { return now; }});
  const Scene kReady{"stream", "STREAMING", "a key kept, shown as stars", {}, "", false};
  const Scene kLive{"stream-live", "STREAMING, LIVE", "the settings dim, STOP lit", {}, "", false};
  for (const Scene* s : {&kReady, &kLive}) {
    if (s == &kLive)
      now = {.state = State::live,
             .key_kept = true,
             .says =
                 "Live to Twitch for 12 minutes at 5.8 Mbit/s. Your viewers see this window and "
                 "hear what you hear."};
    ui::Menu m = menu::build_menu(menu::rtcw_menu());
    m.open("options");
    m.open(menu::kStreamPage);
    page.fill(m, con, false, false);
    m.focus("go");
    ui::DrawList list;
    list.begin(frame.width, frame.height);
    menu::rtcw_look().draw(&art, list, m, frame, nullptr);
    shoot(l, *s, list, frame);
  }
}

void run(lab::Lab& l) {
  ge::classic::content::SearchPath files, match;  // the campaign's, and multiplayer's
  std::string error;
  if (!shooters_edge::labs::rtcw_lab_files(l.arg("content"), false, files, error)) {
    l.fail("se-rtcw-menu: " + error, "next: pass --content=<the game's folder of .pk3 files>");
    return;
  }
  shooters_edge::labs::rtcw_lab_files(l.arg("content"), true, match, error);
  const auto find = [&files, &match](std::string_view path, std::vector<uint8_t>& store) {
    const auto bytes = ge::classic::content::find_file(files, path, store);
    // The pictures of the maps servers play are multiplayer's.
    return bytes.empty() ? ge::classic::content::find_file(match, path, store) : bytes;
  };
  const auto art = menu::load_rtcw_look(find);
  if (art == nullptr) {
    l.fail("se-rtcw-menu: the packs do not hold the menu's letters (fonts/fontImage_16.dat)",
           "next: pass --content=<the game's folder of .pk3 files>");
    return;
  }
  const ge::gen3::ScriptOpen texts = [&match](const std::string& path, std::string& text) {
    std::vector<uint8_t> store;
    const auto bytes = ge::classic::content::find_file(match, path, store);
    text.assign(bytes.begin(), bytes.end());
    return !bytes.empty();
  };
  shooters_edge::hud::rtcw_language_files([&texts] { return ge::gen3::ScriptOpen(texts); });
  shooters_edge::hud::rtcw_language_is(std::atoi(l.arg("language").c_str()));
  menu::OwnLookFrame frame;
  frame.width = std::atoi(l.arg("width").c_str());
  frame.height = std::atoi(l.arg("height").c_str());
  frame.t = std::atof(l.arg("t").c_str());
  for (const Scene& s : kScenes) {
    ui::Menu m = menu::build_menu(menu::rtcw_menu());
    for (const char* page : s.pages) m.open(page);
    ui::Page& top = *m.page(m.top().id);
    for (size_t i = 0; i < top.items.size(); ++i)
      if (top.items[i].id == s.focus) top.focus = static_cast<int>(i);
    frame.in_level = s.in_level;
    frame.level_page = m.top().id == "game";
    ui::DrawList list;
    list.begin(frame.width, frame.height);
    if (s.in_level)
      list.rect({0, 0, static_cast<float>(frame.width), static_cast<float>(frame.height)},
                {0.25f, 0.22f, 0.18f, 1});
    menu::rtcw_look().draw(art.get(), list, m, frame, nullptr);
    shoot(l, s, list, frame);
  }
  frame.in_level = frame.level_page = false;
  stream_page(l, *art, frame);
  const auto find_match = [&match](std::string_view path, std::vector<uint8_t>& store) {
    return ge::classic::content::find_file(match, path, store);
  };
  if (const auto theirs = menu::load_rtcw_look(find_match)) {
    match_pages(l, *theirs, frame, texts);
    frame.in_level = frame.level_page = false;
    server_list(l, *theirs, frame);
  }
  shooters_edge::hud::rtcw_language_files({});
  shooters_edge::hud::rtcw_language_is(shooters_edge::hud::kRtcwEnglish);
}

const lab::LabSpec kSpec{
    "se-rtcw-menu",
    lab::LabKind::picture,
    "game:shooters_edge",
    "Return to Castle Wolfenstein's menu in its own look (games/rtcw/menu/rtcw_look.hpp)",
    "ui",
    "Does every page of the menu read in the packs' own letters and pictures, each part where the "
    "game puts it?",
    {
        {"content", "", "the game's base folder of .pk3 files"},
        {"language", "0", "0 English, 1 French, 2 German, 3 Italian, 4 Spanish"},
        {"t", "0.5", "the moment drawn, seconds"},
        {"width", "640", "the picture's width, px"},
        {"height", "480", "the picture's height, px"},
    },
    "off",
    run,
};
GE_LAB(kSpec);

}  // namespace
