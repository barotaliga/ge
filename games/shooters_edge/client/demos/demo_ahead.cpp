// A recording's level read ahead for its models (demo_ahead.hpp).
//
// ge:summary level_models_ahead: a copy of the reader stepped to the level's end, its model list
// ge:keywords demo models ahead level_models_ahead model-list
// ge:skill replay render
// ge:test tests/shooters_edge_demo_ahead_test.cpp
#include "shooters_edge/client/demos/demo_ahead.hpp"

#include <algorithm>

namespace shooters_edge::client {

std::vector<std::string> level_models_ahead(const Demo& at) {
  const std::vector<std::string>& now = at.state.models;
  Demo d = at;
  std::vector<std::string> last = now;
  std::string error;
  while (next_frame(d, error) == DemoRead::frame && d.state.levels == at.state.levels)
    if (d.state.models.size() > last.size()) last = d.state.models;
  if (last.size() < now.size() || !std::equal(now.begin(), now.end(), last.begin())) return now;
  return last;
}

}  // namespace shooters_edge::client
