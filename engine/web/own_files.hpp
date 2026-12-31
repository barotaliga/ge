// A VISITOR'S OWN COPY OF THE GAME (docs/hub.md § A visitor's own files): the packs the visitor
// chose on the hub's Your files page, which copied them into the browser's own storage. They never
// go to the hub. A page that draws the game takes what it needs from them before it asks the hub:
//
// - from a hub that sends everything, a file whose bytes are the ones the list names;
// - from a hub that sends only free content (`FileList::free`), every file by its name, theirs
//   over the free one, and the ones the hub has not got (`own`, `need`) as well. The hub cannot
//   say what a map it lacks draws from, so the game may walk the files found (`OwnWalk`, the
//   same functions it gives the hub).
//
// The packs are a search path read by place (vfs/bytes_at.hpp), so a pack of half a gigabyte costs
// its directory and the files taken.
//
// ge:summary A visitor's own packs in the browser: what a page takes from them before the hub's
// ge:keywords web own-files own-copy visitor packs opfs free-content take_own own_order own-walk
// ge:keywords page_own_files own-first need-map
// ge:skill net
// ge:test tests/web_own_files_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "vfs/search.hpp"
#include "web/file_list.hpp"

namespace ge::web {

using NamedFile = std::pair<std::string, std::vector<uint8_t>>;

// How the game walks files on the page, as `HubSpec::file_needs_in` and `map_files` do on the hub.
struct OwnWalk {
  // What the file `name` names in turn, added to `more`.
  std::function<void(std::string_view name, std::span<const uint8_t> bytes,
                     const vfs::SearchPath& files, std::vector<std::string>& more)>
      file_needs;
  // The files a match on `map` draws from. Without it a page takes the packs' other files whole, up
  // to 128 MB and no other maps.
  std::function<bool(std::string_view map, const vfs::SearchPath& files,
                     std::vector<std::string>& names, std::string& error)>
      map_files;
};

// The stored packs' names (`<folder's place>-<file>`, as the page keeps them) in the order a game
// folder mounts them, lowest first: by folder, numbered packs by number, the others by name.
void own_order(std::vector<std::string>& names);

// Of a free hub's `list`, what `own` holds, into `files`; `names` those names, not to be asked
// of the hub. A file in `held` (`own_held`) is counted and not read again. False with the reason
// in a visitor's words when the list needs a map neither has.
bool take_own(const vfs::SearchPath& own, const OwnWalk& walk, const FileList& list,
              const std::set<std::string>& held, std::vector<NamedFile>& files,
              std::set<std::string>& names, std::string& error);
// The word `held` knows a file of the visitor's by.
std::string own_held(std::string_view name);
// The visitor's copy of `f` when its bytes are the file's.
bool own_copy(const vfs::SearchPath& own, const ListedFile& f, std::vector<uint8_t>& out);

// The page's own (Emscripten builds): the packs kept for the page's game, opened at the first call,
// which suspends the page. Empty when there are none.
const vfs::SearchPath& page_own_files();

}  // namespace ge::web
