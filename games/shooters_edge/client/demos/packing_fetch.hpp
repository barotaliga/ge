// ANOTHER PROGRAM'S FILES, FETCHED FOR A PACKED RECORDING (PackingFiles in demo_archive.hpp:
// Qizmo's, for a `.qwz`). The game ships none of them, and never fetches them unasked: the window
// puts the question on a menu page when such a recording is played and the files are nowhere, and
// plays it once they came; when no address gives them, a page says which folder to copy them to;
// `secli demos fetch-files` is the same for a console.
//
// Each address is tried in turn until one gives the archive, which must be the known one by its
// SHA-256. The program in it is only ever read, never run.
//
// ge:summary The files a packed recording needs of another program, asked for once and fetched
// ge:keywords packing-fetch packing-fetch packing_fetch_start packing_fetch_step packing_question
// ge:keywords qizmo qwz download demo_qizmo_url missing-files packing-desk add_packing_cvars
// ge:skill shooter net
// ge:test tests/shooters_edge_packing_fetch_test.cpp
#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "console/cvar.hpp"
#include "net/http_fetch.hpp"
#include "shooters_edge/client/demos/demo_archive.hpp"
#include "shooters_edge/menu/question_page.hpp"

namespace shooters_edge::client {

struct PackingFetch {
  const PackingFiles* files = nullptr;  // null: nothing is being fetched
  std::vector<std::string> sources;
  size_t at = 0;
  ge::net::HttpOptions options;
  ge::net::HttpFetch http;
  std::string where;  // the folder the files are in, once they came
  std::string error;  // why none came, each address's own reason in it
};

// `sources`: the setting's addresses ("" the packing's own); `proxy` as `cl_http_proxy` has it.
void packing_fetch_start(PackingFetch& f, const PackingFiles& files, std::string_view sources,
                         const std::string& proxy, double now_s);
// True once it is over: `where` says the folder, or `error` why not.
bool packing_fetch_step(PackingFetch& f, double now_s);

// The question before it: "yes", or "no" for anything else.
menu::Question packing_question(const PackingFiles& files);
// The box while they come: how far the download is, and "no" to stop it.
menu::Question packing_progress(const PackingFetch& f);
// The box after it when no address gave the files: what to put where by hand. No address's own
// failure is told. "yes" plays the recording again, with what was put there meanwhile.
menu::Question packing_by_hand(const PackingFiles& files, const std::string& folder);

// A setting for every packing's addresses.
void add_packing_cvars(ge::console::Cvars& cvars);

// The window's: the recording that waits for the answer, then for the files.
struct PackingDesk {
  const PackingFiles* asked = nullptr;  // the question is up
  bool by_hand = false;                 // ... the one of files copied there by hand
  std::string demo;                     // to be played after
  std::vector<std::string> with;        // ... joined by these
  PackingFetch fetch;
};

}  // namespace shooters_edge::client
