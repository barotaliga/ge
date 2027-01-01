#pragma once
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "replay/recording_site.hpp"
namespace ge::replay {
struct KnownSite { std::string words, what; };
struct Part2 { std::vector<KnownSite> known; };
}
