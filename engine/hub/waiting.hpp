// THE LOADING SCREEN (docs/hub.md § The loading screen): what stands in the picture's place on the
// hub's Watch, Demo and Play pages until the game draws: the map's own picture (its banner when
// there is no still), its name, what is played and the scores as the game shows them, with one
// line of what is going on and a bar under it. The same screen carries a match from the front page
// to its first frame: while a TV node starts, while a map is fetched, and over the viewer while it
// downloads and loads, so nothing jumps between them.
//
//   loading_scene(spec, look)        the screen's picture and words (goes in a `.viewer`)
//   loading_wait(spec, look, w)      a whole `.viewer` that waits on the hub: the scene, the line,
//                                    the bar (a share when the size is known, else running)
//   loading_page(spec, title, top, h, every_s)   the page of a wait: its line and bar replaced in
//                                    place every `every_s` seconds; opened anew once it is over,
//                                    or its link with `data-go` followed at once
//   loading_stop(spec, look, why, act)   a `.viewer` that cannot start: the scene, why, what to do
//
// ge:summary The hub's loading screen: the map's picture, the scores, one line and a bar
// ge:keywords hub loading-screen waiting progress curtain fetching starting watch-page play-page
// ge:keywords loading_scene loading_wait loading_page loading_stop loading-look
// ge:skill net
// ge:test tests/hub_waiting_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "hub/api.hpp"
#include "hub/spec.hpp"
#include "hub/stills.hpp"
#include "net/status.hpp"

namespace ge::hub {

// Whose loading screen it is. `status` null: no match to show the scores of (a demo, a map).
struct LoadingLook {
  std::string map;
  std::string game;  // the game whose look and still it takes ("" none)
  const Stills* stills = nullptr;
  const net::Status* status = nullptr;
  std::string tools = {};  // the controls over the picture (picture_buttons.hpp), HTML
};

struct LoadingWait {
  std::string line;           // what is going on, HTML
  int64_t done = 0, all = 0;  // the bar's share; all 0: it runs with no share
};

std::string loading_scene(const HubSpec& spec, const LoadingLook& look);
std::string loading_wait(const HubSpec& spec, const LoadingLook& look, const LoadingWait& wait);
std::string loading_stop(const HubSpec& spec, const LoadingLook& look, const std::string& why,
                         const std::string& act);
// `h`, a whole page that begins with `top` (its head()) and waits on a loading_wait, as the answer
// that follows the wait: never cached, asked again every `every_s` seconds by its own few lines,
// or by the page's refresh with script off.
Answer loading_page(const HubSpec& spec, const std::string& title, const std::string& top,
                    std::string h, int every_s);

}  // namespace ge::hub
