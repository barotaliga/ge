// LAB `menu`: a game's front door drawn by the 2D layer (engine/ui) on the CPU, LOOKED AT. One
// menu (a root page with a prominent PLAY, an options page with every item kind) over every kind
// of backdrop the engine offers (a colour, a gradient, a glow with a vignette, a slowly drifting
// picture, the live scene softened behind a scrim), at the three reference viewports (a desktop,
// a phone held upright, a phone on its side), then driven: the focus moved and the highlight
// caught gliding, a page opened mid-fade, and the picture's drift at its two ends. Last, an
// instrument panel built from every shape the draw list has, at every viewport. Then the pages that
// read other systems (engine/menupages), each driven by script with its events reaching the
// system behind it: the keys page rebinding a key in the console's binds, the replays page
// listing replay files written for the lab and picking one, a text row taking an address typed,
// the servers page sorting and finding the directory's games and picking a route, and the lobby
// page over a session hosted on the simulated network, its READY and TEAM reaching the host.
//
// The picture behind is painted here from value noise (a winter range under a clear sky), so the
// lab needs no asset and no GPU. Every layout is held to `layout_problems`: an item's words wider
// than its slab, a slab out of the safe area or two overlapping fail the lab.
//
// ge:summary Lab: the menu and its backdrops pictured at three viewports, driven, layout-checked
// ge:keywords lab menu main-menu front-door backdrop background gradient vignette scrim drift
// ge:keywords scene viewport portrait landscape phone desktop focus glide ui screenshot
// ge:keywords keys-page replays-page text-entry menupages scripted
// ge:skill ui labs
// ge:test tests/ui_menu_test.cpp
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "lab/lab.hpp"
#include "menupages/keys_page.hpp"
#include "menupages/lobby_page.hpp"
#include "menupages/replays_page.hpp"
#include "menupages/servers_page.hpp"
#include "replay/file.hpp"
#include "ui/background.hpp"
#include "ui/menu_view.hpp"
#include "ui/raster.hpp"

#include "ui_menu_scenes.hpp"

namespace {

using namespace ge::ui;
using namespace ge::lab::menu_scenes;

ge::lab::Picture to_picture(Image img) {
  ge::lab::Picture p;
  p.width = img.width, p.height = img.height;
  p.rgba = std::move(img.rgba);
  return p;
}

}  // namespace

namespace {

void run(ge::lab::Lab& lab) {
  Scenes scenes;
  make_scenes(scenes, lab.arg_num("seed"));
  const Image& soft = scenes.soft;
  const Drift& drift = scenes.drift;
  const std::vector<Backdrop>& backdrops = scenes.backdrops;
  const std::vector<Viewport> viewports = parse_viewports(lab.arg("viewports"));
  if (viewports.empty()) {
    lab.fail("--viewports=" + lab.arg("viewports") + " named no WxH size",
             "run make lab LAB=menu ARGS=--viewports=1280x720,390x844");
    return;
  }

  const MenuStyle st = front_style();
  int problems_total = 0;
  double raster_ms = 0;
  auto shoot = [&](const std::string& id, const std::string& title, const std::string& caption,
                   const std::string& look, Menu& m, MenuView& view, const Backdrop& b, int w,
                   int h, double t) {
    const MenuLayout L = layout_menu(m, w, h, st);
    for (const std::string& p : layout_problems(m, L, st)) {
      problems_total++;
      std::string what = id;
      what.append(": ").append(p);
      lab.fail(what,
               "fix the layout in engine/ui/menu_view.cpp or the menu's words; "
               "rerun `make lab LAB=menu`. Skill: ui.");
    }
    DrawList dl;
    dl.begin(w, h);
    draw_background(dl, b.bg, {0, 0, float(w), float(h)}, t, b.scene ? &soft : nullptr);
    view.draw(dl, m, L, st);
    Image img = make_image(w, h, hex(0x000000));
    const auto t0 = std::chrono::steady_clock::now();
    render(dl, img);
    raster_ms +=
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    lab.shot({id,
              title,
              caption,
              look,
              {{"viewport", std::to_string(w) + "x" + std::to_string(h)},
               {"backdrop", b.id},
               {"page", m.top().id},
               {"t", std::to_string(t)},
               {"scale", std::to_string(L.scale).substr(0, 4)}}},
             to_picture(std::move(img)));
  };

  // 1. The front door over every backdrop, at the first viewport.
  const Viewport& main = viewports.front();
  for (const Backdrop& b : backdrops) {
    Menu m = front_door();
    m.input({});
    MenuView view;
    view.settle(m, layout_menu(m, main.w, main.h, st));
    shoot("door-" + std::string(b.id), "FRONT DOOR OVER " + std::string(b.id),
          "The root page (the game's name, PLAY lit as the focus, a disabled REPLAYS) over " +
              std::string(b.what) + ".",
          "every word readable over the backdrop; PLAY's slab lit red and bigger than the rest; "
          "REPLAYS dimmed; the help bottom left and the stamp bottom right",
          m, view, b, main.w, main.h, 0);
  }

  // 2. Both pages at every viewport, over the drifting picture.
  const Backdrop& image = backdrops[3];
  for (const Viewport& v : viewports) {
    for (const char* page : {"root", "options"}) {
      Menu m = front_door();
      if (std::string(page) == "options") m.open("options");
      m.input({});
      if (std::string(page) == "options") m.focus("volume");
      MenuView view;
      view.settle(m, layout_menu(m, v.w, v.h, st));
      const std::string size = std::to_string(v.w) + "x" + std::to_string(v.h);
      shoot(std::string(page) + "-" + size,
            std::string(page) + " PAGE AT " + size + " (" + v.name + ")",
            std::string("The ") + page + " page laid out for a " + v.name + " screen of " + size +
                (v.h > v.w ? ": the column runs the width, anchored low, the picture above it."
                           : ": the column stands left, the picture's subject to its right."),
            "nothing clipped or overlapping; the words fit their slabs; the column clear of the "
            "edges by its margin; the focused item's hint under the column",
            m, view, image, v.w, v.h, 0);
    }
  }

  // 3. Driven: the focus moved down twice, the highlight caught 2 and 5 frames into its glide,
  // then OPTIONS opened and caught mid-fade.
  {
    Menu m = front_door();
    m.input({});
    MenuLayout L = layout_menu(m, main.w, main.h, st);
    MenuView view;
    view.settle(m, L);
    MenuInput down;
    down.down = true;
    m.input(down);
    m.input(down);
    int settled = -1;
    const Rect target = L.items[static_cast<size_t>(m.top().focus)];
    for (int frames = 0; frames < 120; frames++) {
      view.frame(m, L, 1.0 / 60);
      if (settled < 0 && std::fabs(view.highlight().y - target.y) < 0.5f) settled = frames + 1;
      if (frames == 1 || frames == 4) {
        shoot("glide-" + std::to_string(frames + 1),
              "HIGHLIGHT GLIDING, FRAME " + std::to_string(frames + 1),
              "PLAY to OPTIONS in two presses at 60 Hz; the highlight eases to the focus rather "
              "than jumping, " +
                  std::to_string(frames + 1) + " frames in.",
              "the red slab between PLAY and OPTIONS, nearer OPTIONS on the later frame; the words "
              "stay on their own slabs",
              m, view, backdrops[1], main.w, main.h, 0);
      }
    }
    lab.metric("glide.frames-to-settle", settled, "count");
    if (settled < 0 || settled > 15)
      lab.fail(
          "the highlight took " + std::to_string(settled) + " frames at 60 Hz to reach its item",
          "it should settle within a quarter second: check MenuView::frame's rate in "
          "engine/ui/menu_view.cpp. Skill: ui.");
    MenuInput accept;
    accept.accept = true;
    const auto ev = m.input(accept);
    lab.metric("drive.events-on-open", static_cast<double>(ev.size()), "count");
    L = layout_menu(m, main.w, main.h, st);
    view.frame(m, L, 1.0 / 60);
    view.frame(m, L, 1.0 / 60);
    view.frame(m, L, 1.0 / 60);
    shoot("open-fading", "OPTIONS OPENING, 3 FRAMES IN",
          "OPTIONS pressed: the page fades up and slides in from the left over about 0.2 s; caught "
          "three frames in.",
          "the page part-transparent and a little left of its place; the backdrop unchanged", m,
          view, backdrops[1], main.w, main.h, 0);
  }

  // 4. The drift at both ends of its period.
  for (const double t : {0.0, drift.period_s / 2.0}) {
    Menu m = front_door();
    m.input({});
    MenuView view;
    view.settle(m, layout_menu(m, main.w, main.h, st));
    const std::string at = t == 0 ? "start" : "half";
    shoot("drift-" + at, "DRIFT AT ITS " + std::string(t == 0 ? "START" : "TURN"),
          "The drifting picture at t = " + std::to_string(static_cast<int>(t)) +
              " s of a 24 s period: it zooms from 1.0 to 1.18 and pans left, then back.",
          "the later frame closer in and shifted; the menu exactly where it was", m, view, image,
          main.w, main.h, t);
  }

  // 5. The instrument panel at every viewport: every shape the draw list has.
  const Image frame = panel_frame();
  for (const Viewport& v : viewports) {
    DrawList dl;
    dl.begin(v.w, v.h);
    instruments(dl, v.w, v.h, scenes.range, frame, ui_font(Weight::semibold));
    Image img = make_image(v.w, v.h, hex(0x000000));
    render(dl, img);
    const std::string size = std::to_string(v.w) + "x" + std::to_string(v.h);
    lab.shot({"instruments-" + size,
              "INSTRUMENTS AT " + size,
              "A HUD's instruments from the draw list's shapes: a dial's graded arc band, ticks as "
              "lines, a polygon needle and a hub; a second needle as a box turned about its foot; "
              "a ring meter with round ends; a nine-sliced panel with a line graph; a turned map "
              "under a chevron, clipped to its frame.",
              "smooth edges on every arc, line and needle; the panel's corners crisp at any size; "
              "the map turned inside its square, the chevron upright",
              {{"viewport", size}}},
             to_picture(std::move(img)));
  }

  // 6. The pages that read other systems, driven by script (engine/menupages).
  {
    namespace mp = ge::menupages;
    namespace gc = ge::console;
    Menu m = front_door();
    m.input({});
    MenuView view;
    // The keys page over the console's binds: JUMP rebound by ENTER and a key.
    gc::Binds binds;
    binds.set(gc::BindMode::game, "mouse1", "+attack");
    binds.set(gc::BindMode::game, "space", "+jump");
    binds.set(gc::BindMode::game, "w", "+forward");
    const mp::KeyAction actions[] = {
        {"+attack", "ATTACK"}, {"+jump", "JUMP"}, {"+forward", "FORWARD"}, {"+back", "BACK UP"}};
    mp::KeysPage keys;
    keys.fill(m, "keys", "CONTROLS", actions, binds);
    m.open("keys");
    m.focus("key:1");
    for (const MenuEvent& e : m.input(MenuInput{.accept = true})) keys.event(e);
    keys.fill(m, "keys", "CONTROLS", actions, binds);
    view.settle(m, layout_menu(m, main.w, main.h, st));
    shoot("keys-waiting", "KEYS PAGE WAITING FOR A KEY",
          "CONTROLS over the console's binds: ENTER on JUMP, the row waiting for the next key.",
          "JUMP's value reads Press a key; ATTACK shows MOUSE1, FORWARD W, BACK UP ---", m, view,
          backdrops[1], main.w, main.h, 0);
    keys.key("mouse2", binds);
    m.focus("key:3");
    for (const MenuEvent& e : m.input(MenuInput{.accept = true})) keys.event(e);
    keys.key("s", binds);
    keys.fill(m, "keys", "CONTROLS", actions, binds);
    view.settle(m, layout_menu(m, main.w, main.h, st));
    shoot("keys-bound", "KEYS PAGE AFTER TWO KEYS",
          "MOUSE2 pressed for JUMP (beside SPACE) and S for BACK UP: both straight into the binds.",
          "JUMP reads MOUSE2 or SPACE; BACK UP reads S", m, view, backdrops[1], main.w, main.h, 0);
    const bool bound = binds.get(gc::BindMode::game, "mouse2") == "+jump" &&
                       binds.get(gc::BindMode::game, "s") == "+back";
    lab.metric("pages.keys-bound", bound ? 1 : 0, "count");
    if (!bound)
      lab.fail("the keys page did not bind MOUSE2 to +jump and S to +back",
               "check engine/menupages/keys_page.cpp's key(); rerun make lab LAB=menu. Skill: ui.");
    m.close();

    // The replays page over the replay index: two files written for the lab, the newer picked.
    const std::filesystem::path dir =
        std::filesystem::temp_directory_path() / "ge-menu-lab-replays";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir, ec);
    for (int i = 0; i < 2; i++) {
      ge::replay::ReplayFile f;
      f.log.game = "fall_line";
      f.log.seed = 38 + i;
      f.log.hz = 120;
      f.log.axes = {"steer"};
      f.log.runs.push_back({static_cast<int64_t>(120 * (61 + 64 * i)), {0.0}});
      if (i == 1) f.marks = {{600, "crash", 1}, {4000, "jump", 1}, {9000, "jump", 1}};
      f.recorded = i == 0 ? "2026-11-28 09:00" : "2026-11-29 10:00";
      std::string error;
      if (!ge::replay::save_replay((dir / ("run" + std::to_string(i) + ".ge-replay")).string(), f,
                                   error))
        lab.fail("a replay for the replays page did not write: " + error,
                 "check the temporary folder; rerun make lab LAB=menu. Skill: replay.");
    }
    mp::ReplaysPage replays;
    replays.fill(m, "replays", "REPLAYS", dir.string());
    m.open("replays");
    m.focus("replay:0");
    view.settle(m, layout_menu(m, main.w, main.h, st));
    shoot("replays", "REPLAYS PAGE OVER THE INDEX",
          "REPLAYS filled from a folder of two replay files: newest first, each with its length "
          "and marks.",
          "two rows, 2026-11-29 first with 2:05 and 3 marks, then 2026-11-28 with 1:01; the hint "
          "names the game, the seed and the kinds marked",
          m, view, backdrops[1], main.w, main.h, 0);
    for (const MenuEvent& e : m.input(MenuInput{.accept = true})) replays.event(e);
    const std::string picked = replays.take_picked();
    lab.metric("pages.replays-listed", static_cast<double>(replays.entries().size()), "count");
    if (picked.find("run1") == std::string::npos)
      lab.fail("ENTER on the newest replay picked '" + picked + "', not run1",
               "check engine/menupages/replays_page.cpp's order and event(); rerun make lab "
               "LAB=menu. Skill: ui.");
    std::filesystem::remove_all(dir, ec);
    m.close();

    // A text row: a server's address typed, ENTER hands it on.
    Page& join = m.add_page("join", "JOIN A GAME");
    join.items = {{.id = "address", .text = "ADDRESS", .kind = ItemKind::text},
                  {.id = "back", .text = "BACK", .kind = ItemKind::back}};
    m.open("join");
    m.focus("address");
    m.input(MenuInput{.typed = "192.168.1.20:27501"});
    m.input(MenuInput{.erase = true});
    m.input(MenuInput{.typed = "0"});
    std::string joined;
    for (const MenuEvent& e : m.input(MenuInput{.accept = true}))
      if (e.kind == EventKind::activated && e.item == "address") joined = m.focused()->entry;
    view.settle(m, layout_menu(m, main.w, main.h, st));
    shoot("text-entry", "A TEXT ROW TAKING AN ADDRESS",
          "JOIN A GAME's ADDRESS row: 192.168.1.20:27501 typed, BACKSPACE, then 0; ENTER hands "
          "the address on.",
          "ADDRESS reads 192.168.1.20:27500 with a caret after it", m, view, backdrops[1], main.w,
          main.h, 0);
    lab.metric("pages.text-entered", joined == "192.168.1.20:27500" ? 1 : 0, "count");
    if (joined != "192.168.1.20:27500")
      lab.fail("the text row handed on '" + joined + "', not 192.168.1.20:27500",
               "check the text item in engine/ui/menu.cpp's input(); rerun make lab LAB=menu. "
               "Skill: ui.");
  }

  // 7. The servers page over the directory's games, and the lobby page over a session.
  {
    namespace mp = ge::menupages;
    namespace gn = ge::net;
    Menu m = front_door();
    m.input({});
    MenuView view;
    gn::Directory d;
    const auto game = [](const char* name, int seated, int max, int ping, uint8_t from) {
      gn::DirectoryEntry e;
      e.from = from;
      std::strncpy(e.advert.name, name, gn::kMaxAdvertName);
      e.advert.seated = seated, e.advert.max_players = max;
      e.advert.session = 900 + static_cast<uint64_t>(seated);
      e.ping_ms = ping;
      e.lan = gn::sim_address(7, 2750);
      return e;
    };
    d.entries = {game("Ridge duel", 1, 2, 18, gn::kFoundLan),
                 game("North face", 6, 8, 44, gn::kFoundListed),
                 game("Full house", 8, 8, 9, gn::kFoundListed),
                 game("Night run", 2, 8, -1, gn::kFoundListed)};
    d.entries[1].advert.flags = gn::kAdvertLocked;
    mp::ServersPage servers;
    servers.fill(m, "servers", "FIND A GAME", d, 0);
    m.open("servers");
    m.focus("find");
    for (const MenuEvent& e : m.input(MenuInput{.typed = "o"})) servers.event(e, m);
    servers.fill(m, "servers", "FIND A GAME", d, 0);
    view.settle(m, layout_menu(m, main.w, main.h, st));
    shoot("servers", "SERVERS PAGE OVER THE DIRECTORY",
          "FIND A GAME over four games the directory holds, by ping, FIND narrowed by an o typed: "
          "the full one dimmed, the locked one marked; the two with no o gone.",
          "Full house dimmed first at 9 ms, then North face 44 ms (password); Ridge duel and Night "
          "run gone; FIND reads o with its caret",
          m, view, backdrops[1], main.w, main.h, 0);
    m.focus("server:1");
    for (const MenuEvent& e : m.input(MenuInput{.accept = true})) servers.event(e, m);
    const auto route = servers.take_picked();
    lab.metric("pages.servers-picked", route && !route->lan && route->session == 906 ? 1 : 0,
               "count");
    if (!route || route->lan || route->session != 906)
      lab.fail("ENTER on North face did not give its route through the rendezvous",
               "check engine/menupages/servers_page.cpp's rows and event(); rerun make lab "
               "LAB=menu. Skill: net.");
    m.close();

    // A session on the simulated network: a host and two players; the page is ana's.
    gn::NodeConfig nc;
    nc.protocol = gn::protocol_id("menu-lab", 1);
    nc.channels.count = 1;
    nc.channels.delivery[0] = gn::Delivery::reliable;
    nc.timeout_us = 1000000;
    gn::SimNetwork net = gn::make_sim_network(1, {});
    gn::Transport host_t;
    gn::Node host_n;
    gn::SessionHost host;
    gn::open_sim_transport(host_t, net, gn::sim_address(0, 1));
    nc.accept = true, nc.max_peers = 8, nc.seed = 7;
    gn::node_init(host_n, nc, host_t);
    gn::SessionConfig sc;
    sc.max_players = 4, sc.team_count = 2, sc.seed = 42;
    int64_t now = 0;
    gn::session_host_init(host, sc, host_n, now);
    struct Player {
      gn::Transport t;
      gn::Node n;
      gn::SessionClient s;
    };
    std::vector<std::unique_ptr<Player>> players;
    for (int i = 0; i < 2; i++) {
      auto p = std::make_unique<Player>();
      gn::open_sim_transport(p->t, net, gn::sim_address(static_cast<uint32_t>(i + 1), 1));
      nc.accept = false, nc.max_peers = 1, nc.seed = 100 + static_cast<uint64_t>(i);
      gn::node_init(p->n, nc, p->t);
      gn::session_client_init(p->s, p->n, 0);
      gn::session_client_join(p->s, gn::sim_address(0, 1), i == 0 ? "ana" : "ben", 0, now);
      players.push_back(std::move(p));
    }
    const auto run = [&](int ms) {
      for (int t = 0; t < ms; t += 10) {
        now += 10000;
        gn::sim_advance(net, now);
        gn::node_update(host_n, now);
        gn::session_host_update(host, now);
        for (auto& p : players) gn::node_update(p->n, now), gn::session_client_update(p->s, now);
        gn::node_flush(host_n, now);
        for (auto& p : players) gn::node_flush(p->n, now);
      }
    };
    run(500);
    gn::SessionClient& ana = players[0]->s;
    mp::LobbyPage lobby;
    lobby.fill(m, "lobby", "LOBBY", ana);
    m.open("lobby");
    m.focus("ready");
    for (const MenuEvent& e : m.input(MenuInput{.accept = true})) lobby.event(e, m, ana);
    m.focus("team");
    for (const MenuEvent& e : m.input(MenuInput{.right = true})) lobby.event(e, m, ana);
    run(200);
    lobby.fill(m, "lobby", "LOBBY", ana);
    m.focus("start");
    view.settle(m, layout_menu(m, main.w, main.h, st));
    shoot("lobby", "LOBBY PAGE OVER A SESSION",
          "ana's lobby, two players seated over the simulated network: READY and TEAM pressed, "
          "the rows as the host's roster came back; START hers to press, as the leader.",
          "ana's row with READY, (leader) and (you); ben's row; READY on; START lit", m, view,
          backdrops[1], main.w, main.h, 0);
    const bool reached = ana.me != gn::kNoPlayer && host.players[ana.me].ready;
    lab.metric("pages.lobby-ready-at-host", reached ? 1 : 0, "count");
    if (!reached)
      lab.fail("READY on the lobby page did not reach the host",
               "check engine/menupages/lobby_page.cpp's event(); rerun make lab LAB=menu. "
               "Skill: net.");
  }

  lab.metric("layout.problems", problems_total, "count");
  lab.metric("viewports", static_cast<double>(viewports.size()), "count");
  lab.metric("raster.ms", raster_ms, "ms", ge::lab::Det::measured);
}

const ge::lab::LabSpec kSpec{
    "menu",
    ge::lab::LabKind::picture,
    "engine",
    "engine/ui/menu.hpp, engine/ui/menu_view.hpp, engine/ui/background.hpp, engine/ui/raster.hpp, "
    "engine/menupages/keys_page.hpp, engine/menupages/replays_page.hpp, "
    "engine/menupages/servers_page.hpp, engine/menupages/lobby_page.hpp",
    "ui",
    "Does a menu read over every kind of backdrop at a desktop's, an upright phone's and a phone "
    "on its side's size, does it move smoothly, and do its pages reach the systems they read?",
    {
        {"viewports", "1280x720,390x844,844x390",
         "screen sizes, WxH, comma-separated; the first "
         "is the one every backdrop is shown at"},
        {"seed", "38", "the painted range's noise seed"},
    },
    "--viewports=640x360,390x844,844x390",
    run,
};
GE_LAB(kSpec);

}  // namespace
