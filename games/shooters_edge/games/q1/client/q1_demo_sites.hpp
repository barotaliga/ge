// WHERE QUAKE'S AND QUAKEWORLD'S RECORDINGS LIE ON THE NET, for DEMOS and `secli demos`
// (`ClientModule::demo_sites`): the public archives a player can add, and QuakeWorld Hub as a kind
// of site of its own, `qwhub:`, asked for what he looks for (qw_hub_site.hpp).
//
// ge:summary Quake's known demo archives and QuakeWorld Hub's own kind of site
// ge:keywords q1_demo_sites qwhub known-sites demo_sources challenge-tv public-archives
// ge:skill replay shooter
// ge:test tests/shooters_edge_qw_hub_site_test.cpp
#pragma once

namespace ge::replay {
struct SiteReading;
}

namespace shooters_edge::client {

void q1_demo_sites(ge::replay::SiteReading& out);

}  // namespace shooters_edge::client
