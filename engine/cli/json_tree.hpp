// THE JSON TREE under the command line's names. The tree itself is core/json_tree.hpp's.
//
// ge:summary core/json_tree.hpp's JSON tree under ge::cli's names
// ge:keywords cli json tree parse_json dump_json
// ge:skill agent-interface
// ge:test tests/cli_model_test.cpp
#pragma once

#include "core/json_tree.hpp"

namespace ge::cli {

using core::dump_json;
using core::JsonMember;
using core::JsonNode;
using core::parse_json;

}  // namespace ge::cli
