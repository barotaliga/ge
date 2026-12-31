// YOUR FILES (docs/hub.md § A visitor's own files): the page where a visitor picks the folder of
// their own copy of a game. The browser copies the packs in it into its own storage (OPFS,
// `own/<game>/<folder's place>-<file>`), nothing goes to the hub, and the pages that draw that game
// take what they need from there first (web/own_files.hpp).
//
// The game says which of the folders in its install hold packs, in the order it mounts them
// (`HubGame::own_folders`); a game that names none has the packs right in the picked folder.
//
//   files_answer(spec, site, target, out)  `/files` answered; false for another path, or a hub
//                                          whose pages draw no game
//
// ge:summary The hub's Your files page: a visitor's own packs copied into the browser's storage
// ge:keywords hub files-page your-files own-files own-copy folder picker opfs quota remove packs
// ge:skill net
// ge:test tests/hub_files_page_test.cpp
#pragma once

#include <string>
#include <string_view>

#include "hub/api.hpp"
#include "hub/pages.hpp"
#include "hub/spec.hpp"

namespace ge::hub {

// Whether the hub's pages draw a game out of its files at all.
bool draws_files(const HubSpec& spec);
bool files_answer(const HubSpec& spec, const Site& site, std::string_view target, Answer& out);
// The line under a picture on a hub that sends only free content; "" on one that sends all.
std::string free_note(const Site& site);

}  // namespace ge::hub
