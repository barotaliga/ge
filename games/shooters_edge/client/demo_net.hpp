// THE RECORDINGS KEPT ON THE NET, listed by DEMOS beside the player's own (menu/demos_page.hpp): a
// community's hub, a relay's own list, an Internet Archive item, a GitHub repository
// (tv_demo_source.hpp reads each). `demo_sources` names them, none until the player adds one: ADD
// FROM THE NET in DEMOS' folders types an address, and `hub.example.org` alone is a hub.
//
//   DemoNet net;                       // outlives the menu and the console
//   net.attach(console, menu.demos());
//   net.show_game(id, kinds, folder);  // at the start and after every switch
//   ... each frame: net.frame(now);
//
// - NOTHING IS ASKED until DEMOS is opened; a site is then listed once, and again by an opening ten
//   minutes later. What a site says of a match (or its file's name does) is its line.
// - A RECORDING is `net:<site>|<its key>` in the page. ENTER fetches it into `folder` (the player's
//   own, which the library searches), one folder a site, and it plays from there; fetched once, it
//   is his: the list then has the file and no longer the site's line.
// - A FETCHED FILE has its whole bytes and its archive's checks passed before it has its name.
//
// ge:summary Demos on the net in DEMOS: the sites listed, one recording fetched when it is picked
// ge:keywords demo-net demo_sources hub relay archive-org github download fetch online demos
// ge:keywords add-site remote-recordings progress net-demos
// ge:skill replay net
// ge:test tests/shooters_edge_demo_net_test.cpp
#pragma once

#include <deque>
#include <map>
#include <string>
#include <vector>

#include "shooters_edge/client/tv_demo_source.hpp"

namespace ge::console {
class Console;
}
namespace shooters_edge::menu {
class DemosPage;
}

namespace shooters_edge::client {

class DemoNet {
 public:
  // The setting on `con`, the recordings shown by `page`. Both outlive this.
  void attach(ge::console::Console& con, menu::DemosPage& page);
  // The game loaded: the endings of its recordings, and where those fetched go.
  void show_game(const std::string& id, std::vector<std::string> kinds, const std::string& folder);
  void frame(double now_s);

  // An address typed by the player, added to the setting: "" done, else why not.
  std::string add(const std::string& address);
  void remove(const std::string& site);
  std::vector<std::string> sites() const;
  // By the page's path for one: fetched, or its fetch joined; the file it is on this computer ("":
  // not yet); how its fetch stands ("" none was asked for).
  void fetch(const std::string& path);
  std::string file(const std::string& path) const;
  std::string words(const std::string& path) const;
  bool listing() const;  // a site is being asked

 private:
  struct Site {
    std::string named;
    SourceListing list;
    double listed_s = -1;  // when it was last asked
    bool shown = false;    // what came is in the page
  };
  struct Known {
    const SourceRecording* recording = nullptr;  // in its site's list
    std::string file;                            // where it goes
  };
  struct Fetch {
    std::string path, file, error;
    SourceFetch fetch;
    bool begun = false, ended = false;
  };
  void read_sites();
  void show();
  void step_fetch(double now_s);
  ge::net::HttpOptions http() const;

  ge::console::Console* con_ = nullptr;
  menu::DemosPage* page_ = nullptr;
  std::string setting_, read_;  // demo_sources, and what `sites_` was read from
  std::string id_, folder_;
  std::vector<std::string> kinds_;
  std::deque<Site> sites_;  // a deque: `known_` points into them
  std::map<std::string, Known> known_;
  std::deque<Fetch> fetches_;  // in the order asked for, one at a time
  int opened_ = 0;
};

}  // namespace shooters_edge::client
