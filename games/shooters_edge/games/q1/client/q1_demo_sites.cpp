// Quake's and QuakeWorld's recordings on the net (q1_demo_sites.hpp).
//
// ge:summary Quake's known demo archives and QuakeWorld Hub's own kind of site
// ge:keywords q1_demo_sites qwhub known-sites challenge-tv
// ge:skill replay shooter
// ge:test tests/shooters_edge_qw_hub_site_test.cpp
#include "shooters_edge/games/q1/client/q1_demo_sites.hpp"

#include <string>
#include <string_view>

#include "replay/library_search.hpp"
#include "replay/recording_site.hpp"
#include "shooters_edge/games/q1/client/qw_hub_site.hpp"

namespace shooters_edge::client {

void q1_demo_sites(ge::replay::SiteReading& out) {
  out.own.push_back(
      {.word = "qwhub:",
       .find = [](const ge::replay::SiteGet& get, const ge::replay::RecordingSite&,
                  std::string_view words, ge::replay::SiteListing& list, std::string& why) {
         return find_at_hub(get, words, ge::replay::player_today(), list.recordings, why);
       }});
  out.known.push_back({"qwhub:", "QuakeWorld Hub: the matches played on today's servers"});
  out.known.push_back({"archive:Challenge-TV_challenge-tv.com_demostorage_Quakeworld",
                       "QuakeWorld matches Challenge-TV kept, 1998 and on, at archive.org"});
  out.known.push_back({"archive:Challenge-TV_challenge-tv.com_demostorage_Quake_1",
                       "Quake matches Challenge-TV kept, at archive.org"});
}

}  // namespace shooters_edge::client
