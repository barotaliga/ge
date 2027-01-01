// A CONTENT PACK'S FILES FETCHED BY HASH (Emscripten builds only, GE_WEB; docs/hub.md § Playing in
// a browser): the page reads a list (web/file_list.hpp) and takes each file it names that it does
// not hold this session from the browser's own store when the browser kept it before (the Cache
// Storage `browser_store()`, web/unlock.hpp, which a browser gives a secure page: https, or the
// machine itself). What the store lacks comes from the hub: the whole pack when the store lacks
// most of it, since one pack packs smaller than its files one by one, else only the files it lacks,
// in paks made for it (web/file_pak.hpp). Every file is checked against its hash before it is used
// or kept, so a damaged or stale copy is never drawn from; the files from the hub are kept for the
// next visit.
//
// A hub that is fetching the map itself says so (web/file_list.hpp's `ListWait`): the page asks
// again each second, with the source and the bytes so far on the status line, for ten minutes at
// most and one with nothing new.
//
// A visitor's own copy of the game (web/own_files.hpp) is looked in before either.
//
// The files come back as one pack in memory, which the game mounts over what it has.
//
// ge:summary A pack's files fetched by hash into the page, kept in the browser for next time
// ge:keywords web fetch_listed cache-storage browser-cache by-hash file-list content map-change
// ge:skill net
#pragma once

#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "web/own_files.hpp"

namespace ge::web {

struct FileStore {
  std::set<std::string> held;  // the hashes fetched this session, never fetched again
  uint64_t from_hub = 0;       // bytes the hub sent (packed)
  uint64_t from_browser = 0;   // bytes the browser had kept
  uint64_t fetched = 0;        // files the browser did not have
  uint64_t from_own = 0;       // bytes out of the visitor's own packs
  OwnWalk own_walk;            // set by the game, for a hub that sends only free content
  std::string pack;            // the plain pack's hash, of the last list read (web/finer.hpp)
};

// The files `list_url` names that `store` does not hold, fetched and checked, as a pack (`pak`,
// empty when every file was held); `files` the number in it. False with the reason. With
// `progress`, the status line counts the files as they come.
bool fetch_listed(const std::string& list_url, FileStore& store, std::vector<uint8_t>& pak,
                  size_t& files, std::string& error, const std::string& progress = "");

}  // namespace ge::web
