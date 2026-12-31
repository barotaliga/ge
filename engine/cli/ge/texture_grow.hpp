// `ge texture grow`: small painted textures grown larger, every map with them (engine/blueprint,
// docs/blueprint.md).
//
//   ge texture grow <picture.png>... [--scale=8] [--material=<word>] [--out=<dir>]
//       writes <name>_albedo, _normal, _orm and _height.png a picture; the names and layouts are
//       those `ge texture bake` writes
//
// ge:summary ge texture grow: small pictures into large ones with normal, ORM and height maps
// ge:keywords cli ge texture grow upscale enlarge blueprint png maps normal orm height
// ge:skill agent-interface textures
// ge:test tests/cli_texture_test.cpp
#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "cli/ge/finding.hpp"

namespace ge::cli {

Outcome run_texture_grow(const std::filesystem::path& repo, const std::vector<std::string>& files,
                         int scale, const std::string& material, const std::string& out);

}  // namespace ge::cli
