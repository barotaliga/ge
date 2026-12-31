// LAB `server-browser`: the server browser page (engine/serverlist) before a master's fifteen
// hundred servers on the simulated network. The page is opened with nothing kept, closed, opened
// again a minute, a day and ten seconds later, and left open for ten minutes; how many packets each
// sends is in the digest, so is how many servers each search finds. MEASURED: the open that lays
// the kept servers in and shows them, a letter typed, a frame while it all comes in, and the frame
// that hands the index to its writer. On the release preset a letter is to cost under 1 ms and the
// open less than one frame.
//
// No packet leaves the process: nothing here may ask a public server or master.
//
// ge:summary Lab: 1500 servers in the browser: packets per open, search and open timed, pictured
// ge:keywords lab bench server-browser server-index search kept-servers gentle packets reopen
// ge:keywords timing
// ge:skill net labs perf ui
// ge:test tests/serverlist_known_test.cpp
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/num_text.hpp"
#include "core/prng.hpp"
#include "lab/lab.hpp"
#include "net/sim_network.hpp"
#include "serverlist/server_browser.hpp"
#include "ui/font.hpp"
#include "ui/list_page.hpp"
#include "ui/raster.hpp"

namespace {

using namespace ge;
using lab::Det;
using Clock = std::chrono::steady_clock;

double ms_since(Clock::time_point t0) {
  return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}

constexpr uint32_t kFirstNode = 100;

std::vector<net::ServerInfo> g_servers;  // what node kFirstNode + i says of itself

size_t put_word(uint8_t* out, size_t cap, uint8_t c) {
  if (cap == 0) return 0;
  out[0] = c;
  return 1;
}
size_t ask_status(uint8_t* out, size_t cap) { return put_word(out, cap, '?'); }
size_t ask_master(uint8_t* out, size_t cap) { return put_word(out, cap, 'm'); }
// A server's answer is its number: the page's work is the lab's subject, not a protocol's.
bool read_status(const uint8_t* data, size_t size, net::ServerInfo& out) {
  if (size != 3 || data[0] != '!') return false;
  out = g_servers.at(static_cast<size_t>(data[1]) << 8 | data[2]);
  return true;
}
bool read_master(const uint8_t* data, size_t size, std::vector<net::Address>& out) {
  if (size < 1 || data[0] != 'M') return false;
  for (size_t i = 1; i + 1 < size; i += 2)
    out.push_back(
        net::sim_address(kFirstNode + (static_cast<uint32_t>(data[i]) << 8 | data[i + 1]), 27500));
  return true;
}

net::ServerInfo a_server(core::Rng& rng, size_t i) {
  constexpr const char* kMaps[] = {"base1", "yard", "locks", "foundry", "spire", "canal", "crypt"};
  constexpr const char* kModes[] = {"ffa", "duel", "2on2", "4on4", "ctf"};
  constexpr const char* kNames[] = {"Aske", "Bruni", "Nabbe", "Kvist", "Orla", "Tove", "Ylva"};
  const auto pick = [&](int n) { return static_cast<int>(core::next(rng) * n); };
  net::ServerInfo s;
  s.name = "Server " + std::to_string(i) + " of " + kNames[pick(7)];
  s.map = kMaps[pick(7)];
  s.mode = kModes[pick(5)];
  s.game = pick(3) == 0 ? "arena" : "classic";
  s.max_players = 4 + pick(13);
  s.players = pick(4) == 0 ? 1 + pick(s.max_players) : 0;
  s.locked = pick(12) == 0;
  for (int p = 0; p < s.players; p++) {
    net::ServerPlayer who;
    // One draw a statement: in one expression each compiler draws in an order of its own.
    who.name = kNames[pick(7)];
    who.name += std::to_string(pick(90));
    who.team = s.mode == "4on4" ? (p % 2 == 0 ? "red" : "blue") : "";
    who.frags = pick(60);
    who.ping_ms = 10 + pick(90);
    s.roster.push_back(std::move(who));
  }
  s.keys = {{"timelimit", std::to_string(5 * (1 + pick(4)))},
            {"fraglimit", std::to_string(10 * pick(6))},
            {"version", "sample 1." + std::to_string(pick(9))},
            {"admin", "someone"},
            {"needpass", s.locked ? "1" : "0"}};
  return s;
}

// The master and its servers on one simulated network, and the player's clock.
struct World {
  net::SimNetwork sim;
  net::Transport mine, master;
  std::vector<net::Transport> hosts;
  int64_t start_s = 1700000000;
  double worst_frame_ms = 0, frames_ms = 0;
  int frames = 0;

  explicit World(size_t count, core::Rng& rng) : sim(net::make_sim_network(5, {})) {
    net::open_sim_transport(mine, sim, net::sim_address(1, 27001));
    net::open_sim_transport(master, sim, net::sim_address(2, 27000));
    hosts.resize(count);
    g_servers.clear();
    for (size_t i = 0; i < count; i++) {
      const uint32_t node = kFirstNode + static_cast<uint32_t>(i);
      net::LinkConditions far;
      far.latency_ms = 4 + core::next(rng) * 90;
      net::sim_set_path(sim, 1, node, far);
      net::open_sim_transport(hosts[i], sim, net::sim_address(node, 27500));
      g_servers.push_back(a_server(rng, i));
    }
  }
  ~World() {
    net::close_transport(mine);
    net::close_transport(master);
    for (net::Transport& t : hosts) net::close_transport(t);
  }
  World(const World&) = delete;
  World& operator=(const World&) = delete;

  void answer(int64_t now) {
    uint8_t buf[16];
    net::Address from;
    while (net::transport_receive(master, buf, sizeof buf, from, now) >= 0) {
      constexpr size_t kAPacket = 200;
      for (size_t at = 0; at < hosts.size(); at += kAPacket) {
        std::vector<uint8_t> all{'M'};
        for (size_t i = at; i < std::min(hosts.size(), at + kAPacket); i++) {
          all.push_back(static_cast<uint8_t>(i >> 8));
          all.push_back(static_cast<uint8_t>(i));
        }
        net::transport_send(master, from, all.data(), all.size(), now);
      }
    }
    for (size_t i = 0; i < hosts.size(); i++)
      while (net::transport_receive(hosts[i], buf, sizeof buf, from, now) >= 0) {
        if (i % 15 == 14) continue;  // one in fifteen is listed and never answers
        const uint8_t r[3] = {'!', static_cast<uint8_t>(i >> 8), static_cast<uint8_t>(i)};
        net::transport_send(hosts[i], from, r, sizeof r, now);
      }
  }

  void run(serverlist::ServerBrowser& page, double seconds, double step) {
    for (int64_t left = std::llround(seconds / step); left > 0; left--) {
      const auto t0 = Clock::now();
      page.frame(step);
      const double ms = ms_since(t0);
      worst_frame_ms = std::max(worst_frame_ms, ms);
      frames_ms += ms;
      frames++;
      const int64_t now = page.clock_us();
      net::sim_advance(sim, now);
      answer(now);
    }
  }
  // Until every server has answered or been given up.
  void settle(serverlist::ServerBrowser& page, double step) {
    for (int n = 0; n < 60 && (n == 0 || page.refreshing()); n++) run(page, 1, step);
  }
};

double packets(const serverlist::ServerBrowser& page) {
  const net::ServerListStats& s = page.list().stats;
  return static_cast<double>(s.queries + s.more_queries + s.master_asks);
}

// Letters of one width, as a game's bitmap font has them: each in the middle of its own cell.
ui::PageLetters block_letters(float unit) {
  static const ui::MenuStyle style;
  ui::PageLetters l = ui::style_letters(style, unit);
  const ui::Font* font = &ui::ui_font(ui::Weight::medium);
  const float cell = l.high * 0.62f, size = l.high;
  l.width = [=](std::string_view t) { return cell * static_cast<float>(t.size()); };
  l.words = [=](ui::DrawList& out, ui::Vec2 at, std::string_view t, ui::LetterRole role) {
    const ui::Color ink = role == ui::LetterRole::plain   ? ui::hex(0xd8a860)
                          : role == ui::LetterRole::faded ? ui::hex(0x8a7a68)
                          : role == ui::LetterRole::key   ? ui::hex(0xffffff)
                                                          : ui::hex(0xf2ece0);
    for (size_t i = 0; i < t.size(); i++)
      out.text(*font, size, at.x + cell * (static_cast<float>(i) + 0.5f), at.y + size * 0.82f,
               t.substr(i, 1), ink, ui::Align::center);
  };
  return l;
}

struct Window {
  int w = 1280, h = 720;
  bool blocks = false;  // letters of one width
};

void picture(lab::Lab& lab, serverlist::ServerBrowser& page, const std::string& id,
             const std::string& title, const std::string& look, const Window& at = {}) {
  ui::DrawList out;
  out.begin(at.w, at.h);
  if (at.blocks)
    page.draw(out, block_letters(static_cast<float>(std::min(at.w, at.h)) / 720), {});
  else
    page.draw(out, {});
  for (const std::string& p : page.problems())
    lab.fail(std::string(id).append(": ").append(p),
             "make it fit in engine/serverlist/browser_draw.cpp; skill: ui");
  ui::Image img = ui::make_image(at.w, at.h, ui::hex(0x26415c));
  ui::render(out, img);
  lab.shot({id, title, "The engine's JOIN A GAME page over made-up servers.", look, {}},
           {img.width, img.height, std::move(img.rgba)});
}

void run(lab::Lab& lab) {
  const auto count = static_cast<size_t>(lab.arg_num("servers"));
  core::Rng rng{41};
  World world(count, rng);
  const std::filesystem::path folder =
      std::filesystem::temp_directory_path() /
      ("ge_server_browser_lab_" + std::to_string(Clock::now().time_since_epoch().count()));
  auto page = std::make_unique<serverlist::ServerBrowser>();
  serverlist::BrowserGame game;
  game.id = "sample";
  game.folder = folder.string();
  game.query.status = ask_status;
  game.query.read_status = read_status;
  game.query.master = ask_master;
  game.query.read_master = read_master;
  game.list_net = &world.mine;
  game.lan_first = 1;  // no broadcast: each server is on a network of its own
  game.lan_last = 0;
  game.masters = {net::to_string(net::sim_address(2, 27000))};
  // A map's picture stands in for the game's: two hills in the colour its name gives.
  game.map_picture = [](ui::DrawList& out, const ui::Rect& box, const std::string& map) {
    const auto shade = static_cast<uint32_t>(map.size() * 37 + static_cast<size_t>(map[0]));
    out.rect(box, ui::hex(0x2a3a50 + (shade << 8 & 0x3f00)));
    out.rect({box.x, box.y + box.h * 0.6f, box.w * 0.6f, box.h * 0.4f}, ui::hex(0x54432e));
    out.rect({box.x + box.w * 0.4f, box.y + box.h * 0.45f, box.w * 0.6f, box.h * 0.55f},
             ui::hex(0x6a5236));
    return true;
  };
  game.unix_now = [&] { return world.start_s + page->clock_us() / 1000000; };

  constexpr double kStep = 1.0 / 60;
  page->open(game);
  world.settle(*page, kStep);
  lab.metric("packets.first-open", packets(*page), "");
  lab.metric("shown.first-open", double(page->rows().size()), "");
  lab.metric("frame.usual", world.frames_ms / world.frames, "ms", Det::measured);
  lab.metric("frame.worst", world.worst_frame_ms, "ms", Det::measured);

  // The page gone and back, as after a launch: the index is all it has.
  int64_t clock_s = 0;
  const auto relaunch = [&](int64_t later_s) {
    clock_s = page->clock_us() / 1000000 + later_s;
    page = nullptr;
    page = std::make_unique<serverlist::ServerBrowser>();
    page->frame(static_cast<double>(clock_s));  // the network's time goes on
    const auto t0 = Clock::now();
    page->open(game);
    return ms_since(t0);
  };
  struct Again {
    const char* name;
    int64_t later_s;
  };
  double open_ms = 0;
  for (const Again& a : {Again{"after-10-s", 10}, {"after-a-minute", 60}, {"after-a-day", 86400}}) {
    open_ms = std::max(open_ms, relaunch(a.later_s));
    const std::string name = a.name;
    lab.metric("shown.at-once." + name, double(page->rows().size()), "");
    if (name == "after-a-day")
      picture(lab, *page, "servers-at-once", "THE SERVERS A DAY LATER, BEFORE ANY ANSWERED",
              "a whole list with maps, players and pings, though nothing came in yet");
    world.settle(*page, kStep);
    lab.metric("packets." + name, packets(*page), "");
  }
  lab.metric("open.worst", open_ms, "ms", Det::measured);
  const double before = packets(*page);
  world.run(*page, 600, 0.1);
  lab.metric("packets.ten-minutes-on-it", packets(*page) - before, "");

  constexpr std::pair<const char*, const char*> kAsked[] = {
      {"one-letter", "e"},          {"map", "map:spire"},
      {"player", "player:nabbe"},   {"figures", "ping:<40 players:>0"},
      {"setting", "timelimit:20"},  {"several", "4on4 red -crypt free:>0"},
      {"mark", "is:locked"},        {"no-such", "zzzzz"},
      {"quoted", "\"of ylva\" ffa"}};
  lab::LabTable table{"searches", {"asked", "words", "found", "ms"}, {}};
  double worst = 0;
  for (const auto& [name, words] : kAsked) {
    double ms = 1e9;
    for (int n = 0; n < 5; n++) {
      page->set_search("");
      const auto t0 = Clock::now();
      page->set_search(words);
      ms = std::min(ms, ms_since(t0));
    }
    worst = std::max(worst, ms);
    lab.metric("found." + std::string(name), double(page->rows().size()), "");
    table.rows.push_back(
        {name, words, std::to_string(page->rows().size()), core::num::to_fixed(ms, 3)});
  }
  lab.table(std::move(table), Det::measured);
  lab.metric("search.worst", worst, "ms", Det::measured);
  page->set_search("");
  picture(lab, *page, "servers-wide", "A VERY WIDE WINDOW",
          "more of each name, and a wider panel about the server picked", {2560, 1080});
  picture(lab, *page, "servers-blocks", "LETTERS OF ONE WIDTH",
          "the columns line up as they do in letters of many widths", {1280, 720, true});
  picture(lab, *page, "servers-phone", "A PHONE HELD UPRIGHT",
          "the panel still beside the list, the keys over more lines", {720, 1280});
  picture(lab, *page, "servers-phone-blocks", "A PHONE HELD UPRIGHT, LETTERS OF ONE WIDTH",
          "the panel under the list, and no words over others", {720, 1280, true});
  page->set_search("player:nabbe ping:<60");
  picture(lab, *page, "servers-search", "A PLAYER LOOKED FOR, NEAR",
          "the words in the search line, every row with a player of that name and a ping under 60");
  serverlist::BrowserInput key;
  key.preview = true;
  page->input(key);
  picture(
      lab, *page, "server-preview", "ONE SERVER'S MATCH, ON SPACE",
      "its map's picture behind, the server between two dark bands, every player in the middle");
  key.preview = false;
  key.back = true;
  page->input(key);
  key.back = false;
  key.panel = true;
  page->input(key);
  picture(lab, *page, "server-filters", "THE FILTERS, ON V",
          "a row a filter beside the list, its value at the right");
  page->input(key);
  key.panel = false;
  key.columns = true;
  page->input(key);
  picture(lab, *page, "server-columns", "THE COLUMNS, ON C",
          "every column in its order beside the list, the ones left out say HIDDEN");
  page = nullptr;
  std::error_code none;
  std::filesystem::remove_all(folder, none);
}

const lab::LabSpec kSpec{
    "server-browser",
    lab::LabKind::bench,
    "engine",
    "engine/serverlist/server_browser.hpp",
    "net",
    "How much does the server browser ask of the network, and how fast does it open and search?",
    {{"servers", "1500", "how many servers the master lists"}},
    "--servers=200",
    run,
};
GE_LAB(kSpec);

}  // namespace
