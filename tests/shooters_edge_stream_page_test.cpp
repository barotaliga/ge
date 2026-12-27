// games/shooters_edge/menu/stream_page: OPTIONS > STREAMING. The key pasted into its row shows as
// stars, goes to the window's desk alone and is in no row, setting or console line after; it is
// taken by ENTER, by leaving the row and by START; the picks set the stream_ settings; an address
// pasted with a key loses the key; START becomes STOP while a stream runs, the rows above it held;
// leaving the page forgets what was half typed.
//
// ge:summary Test: the STREAMING page, the key as stars and nowhere else, start and stop
// ge:keywords test stream-page streaming stream-key stars start stop desk menu_stream
// ge:skill ui replay testing
#include <string>
#include <vector>

#include "broadcast/broadcast_cfg.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/stream_page.hpp"

namespace sm = shooters_edge::menu;
using namespace ge::ui;

namespace {

constexpr const char* kKey = "live_4711_AbCdEf-secret";

struct World {
  ge::console::Console con;
  ge::broadcast::StreamSettings settings;
  sm::GameMenu m;
  sm::Host host;
  sm::StreamView now;
  std::vector<std::string> kept;
  int starts = 0, stops = 0;

  World() {
    ge::broadcast::add_stream_cvars(con, &settings);
    m.add_cvars(con);
    host.console = &con;
    m.stream_page().set_desk({.view = [this] { return now; },
                              .look = {},
                              .keep =
                                  [this](std::string_view k) {
                                    kept.emplace_back(k);
                                    now.key_kept = true;
                                    return std::string("The key is kept in the keychain.");
                                  },
                              .forget =
                                  [this] {
                                    now.key_kept = false;
                                    return std::string("Gone.");
                                  },
                              .start =
                                  [this] {
                                    starts++;
                                    now.state = sm::StreamView::State::connecting;
                                  },
                              .stop =
                                  [this] {
                                    stops++;
                                    now.state = sm::StreamView::State::ending;
                                  }});
    con.execute("menu_stream");
    con.run();
    frame({});
  }
  void frame(const MenuInput& in) { m.update(in, false, host, 0.016); }
  void type(std::string text) {
    MenuInput in;
    in.typed = std::move(text);
    frame(in);
  }
  void press(bool MenuInput::*k) {
    MenuInput in;
    in.*k = true;
    frame(in);
  }
  const Page& page() { return *m.main().page("stream"); }
  const Item* row(std::string_view id) { return page().find(id); }
  bool said_anywhere(std::string_view text) {
    for (const Item& it : page().items)
      if (it.entry.find(text) != std::string::npos || it.text.find(text) != std::string::npos ||
          it.hint.find(text) != std::string::npos)
        return true;
    for (const ge::console::Cvar* v : con.cvars().sorted())
      if (v->value.find(text) != std::string::npos) return true;
    return false;
  }
};

}  // namespace

TEST(a_pasted_key_shows_as_stars_and_goes_to_the_desk_alone) {
  World w;
  CHECK(w.m.main().top().id == "stream");
  CHECK(w.m.main().focus("key"));
  w.type(std::string(" ") + kKey + "\n");
  CHECK(w.row("key")->entry == "************");
  CHECK(!w.said_anywhere("4711"));
  CHECK(w.kept.empty());
  w.press(&MenuInput::accept);
  CHECK(w.kept == std::vector<std::string>{kKey});
  CHECK(w.row("key")->entry == "********");  // kept: its length no longer told
  CHECK(!w.said_anywhere("4711"));
  CHECK(w.row("says0") != nullptr && w.row("says0")->text == "The key is kept in the keychain.");
  // Leaving the row keeps it as well.
  w.type("another");
  w.press(&MenuInput::down);
  CHECK(w.kept.size() == 2 && w.kept.back() == "another");
  // Leaving the page half typed forgets it.
  w.m.main().focus("key");
  w.type("third");
  w.press(&MenuInput::back);
  CHECK(w.m.main().top().id == "options");
  CHECK(w.kept.size() == 2);
}

TEST(start_becomes_stop_and_the_rows_are_held) {
  World w;
  w.m.main().focus("key");
  w.type(kKey);
  w.m.main().focus("go");
  w.press(&MenuInput::accept);
  CHECK(w.starts == 1 && w.kept.size() == 1);
  CHECK(w.row("go")->text == "STOP STREAMING");
  for (const char* id : {"service", "key", "size", "fps", "upload"})
    CHECK_MSG(w.row(id)->disabled, id);
  CHECK(w.row("forget") == nullptr);
  w.press(&MenuInput::accept);
  CHECK(w.stops == 1 && w.row("go")->disabled);
}

TEST(the_picks_set_the_settings_and_an_address_loses_its_key) {
  World w;
  CHECK(w.row("address") == nullptr);
  w.m.main().focus("size");
  w.press(&MenuInput::right);
  CHECK(w.settings.size == "1080p");
  w.m.main().focus("service");
  w.press(&MenuInput::left);  // round to the last: a server of the player's own
  CHECK(w.settings.service == "custom");
  CHECK(w.row("address") != nullptr);
  CHECK(w.m.main().focus("address"));
  w.type(std::string("rtmps://live.example.test/app/") + kKey);
  CHECK(w.settings.server == "rtmps://live.example.test/app");
  CHECK(w.settings.pasted == ge::broadcast::StreamKey(kKey));
  CHECK(w.row("address")->entry == "rtmps://live.example.test/app");
  CHECK(!w.said_anywhere("4711"));
}

TEST(a_kept_key_is_one_press_from_live_and_can_be_forgotten) {
  World w;
  w.now.key_kept = true;
  w.con.execute("menu_stream");
  w.con.run();
  w.frame({});
  CHECK(w.m.main().focused() != nullptr && w.m.main().focused()->id == "go");
  CHECK(w.row("forget") != nullptr);
  w.m.main().focus("forget");
  w.press(&MenuInput::accept);
  CHECK(!w.now.key_kept && w.row("forget") == nullptr);
}
