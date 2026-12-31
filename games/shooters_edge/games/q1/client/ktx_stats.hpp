// THE STATISTICS A KTX SERVER HIDES IN ITS RECORDING, over into the metadata standard
// (docs/demo-metadata/README.md § Appendix A): one JSON object at a match's end, cut into pieces
// among the data no client sees (demo.hpp's `HiddenBlock`, the kind `kHiddenStats`). Every piece
// begins with its number, two bytes, the last one's 0; the text is the pieces' in the file's order.
//
// ge:summary KTX's hidden match statistics read into a gathered match's rows
// ge:keywords ktx statistics mvd hidden-block json demo-metadata acc pickups damage spree control
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_metadata_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/client/demos/demo_metadata.hpp"

namespace shooters_edge::client {

inline constexpr uint16_t kHiddenStats = 3;

// The JSON texts among `blocks`, in order: one a match. A text with no last piece is left out.
std::vector<std::string> ktx_texts(std::span<const HiddenBlock> blocks);

struct KtxTold {
  std::string date;  // the final whistle, as the standard writes it; "" none
  std::string event;
};

// `text` into `m`, whose rows get every figure it has as `told`. False when it is no such object.
bool read_ktx_stats(std::string_view text, DemoGather& g, GatherMatch& m, KtxTold& told);

// What the standard calls the mode a KTX server names (`2on2`, `ctf`, `clan-arena`); "" unknown.
std::string_view ktx_mode(std::string_view word);

}  // namespace shooters_edge::client
