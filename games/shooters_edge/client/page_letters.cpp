// A hub page's letters drawn large as its files open (page_letters.hpp).
//
// ge:summary Has the game's letters traced into the page's memory and tells the search path
// ge:keywords page_letters web viewer letters made_cache write_letters
// ge:skill net classicenhance ui
// ge:test tests/shooters_edge_watched_player_test.cpp
#include "shooters_edge/client/page_letters.hpp"

#if SE_CLASSIC_ENHANCE
#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>

#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classicenhance/letters_cache.hpp"
#endif

namespace shooters_edge::client {

#if SE_CLASSIC_ENHANCE
bool page_letters(const SearchPath& files, const GameAdapter& game) {
  const ge::classic::content::Profile* content = ge::classic::content::find_profile(game.game->id);
  if (content == nullptr) return false;
  std::error_code none;
  const std::filesystem::path dir = std::filesystem::temp_directory_path(none) /
                                    ("se_page_letters_" + std::string(game.game->id));
  if (none) return false;
  if (files.made_cache->empty()) {
    std::string error;
    const int n = ge::classicenhance::write_letters(files, *content, dir, &error);
    if (!error.empty()) std::fprintf(stderr, "shooters_edge_viewer: %s\n", error.c_str());
    if (n > 0 && error.empty()) *files.made_cache = dir.string();
  }
  // What the hub sent is read before them: these fill in the letters it has not sent yet.
  const std::filesystem::path cache = ge::classic::content_cache(files);
  if (!files.made_cache->empty() && cache != *files.made_cache)
    std::filesystem::copy(
        *files.made_cache, cache,
        std::filesystem::copy_options::recursive | std::filesystem::copy_options::skip_existing,
        none);
  return !cache.empty();
}
#else
bool page_letters(const SearchPath&, const GameAdapter&) { return false; }
#endif

}  // namespace shooters_edge::client
