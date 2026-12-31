// One shot's pellets told by the body they struck. Quake's rules count a shotgun's shot as one
// blow (quake_pellets): a body bursts by what the whole shot did to it, and one already dead takes
// nothing more. So another game's shotgun in Quake's slot (classic remix) gives its pellets the
// same way: each body struck is told once, with how many pellets met it.
//
// ge:summary A shot's pellets gathered by the body they struck, so the shot is one blow to it
// ge:keywords pellets shotgun one-blow gib gib-health remix cr_items q2-arms q3-arms
// ge:skill quakec shooter
// ge:test tests/shooters_edge_campaign_gib_test.cpp
#pragma once

#include <cstdint>

namespace shooters_edge::server::rules {

struct PelletsMet {
  static constexpr int kMost = 24;  // no shot throws more pellets than this
  struct Body {
    int32_t ent = 0;
    int pellets = 0;
  };
  Body bodies[kMost];
  int count = 0;

  void add(int32_t ent) {
    for (int i = 0; i < count; i++)
      if (bodies[i].ent == ent) {
        bodies[i].pellets++;
        return;
      }
    if (count < kMost) bodies[count++] = {ent, 1};
  }
};

}  // namespace shooters_edge::server::rules
