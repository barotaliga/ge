// `ge texture grow` over engine/blueprint (texture_grow.hpp).
//
// ge:summary Reads PNGs, grows each and writes its maps, with what it was taken for
// ge:keywords cli texture grow upscale blueprint png maps
// ge:skill agent-interface textures
// ge:test tests/cli_texture_test.cpp
#include "cli/ge/texture_grow.hpp"

#include <chrono>
#include <optional>

#include "blueprint/maps.hpp"
#include "cli/ge/json.hpp"
#include "core/num_text.hpp"
#include "lab/png.hpp"

namespace ge::cli {

namespace fs = std::filesystem;

namespace {
std::string size_text(int w, int h) { return std::to_string(w) + "x" + std::to_string(h); }
}  // namespace

Outcome run_texture_grow(const fs::path& repo, const std::vector<std::string>& files, int scale,
                         const std::string& material, const std::string& out) {
  Outcome o;
  blueprint::GrowOptions how;
  how.scale = scale;
  const blueprint::Kind told = blueprint::kind_of_name(material);
  if (!material.empty() && told == blueprint::Kind::unknown) {
    o.findings.push_back(
        {Severity::error, "--material: no material goes by `" + material + "`", "",
         "pass stone, brick, plaster, metal, wood, dirt, grass, glass, water or carpet"});
    return o;
  }
  const fs::path dir = fs::absolute(repo / (out.empty() ? "build/textures" : out));
  std::error_code failed;
  fs::create_directories(dir, failed);
  std::vector<std::string> grown;
  for (const std::string& file : files) {
    const fs::path path = fs::absolute(repo / file);
    const std::optional<lab::Picture> read = lab::read_png(path.string());
    if (!read) {
      o.findings.push_back({Severity::error, "not a PNG the reader takes (8-bit RGB or RGBA)",
                            rel_path(repo, path), "write it again as 8-bit RGBA"});
      continue;
    }
    const lab::Picture& p = *read;
    // A side of 4096 grown is the largest texture every GPU tier takes.
    if (p.width * scale > 4096 || p.height * scale > 4096) {
      o.findings.push_back({Severity::error,
                            size_text(p.width, p.height) + " grown " + std::to_string(scale) +
                                "x is over 4096 pixels a side",
                            rel_path(repo, path), "pass a smaller --scale"});
      continue;
    }
    const std::string name = path.stem().string();
    how.kind = material.empty() ? blueprint::kind_of_name(name) : told;
    const auto t0 = std::chrono::steady_clock::now();
    const blueprint::Grown g =
        blueprint::grow(blueprint::planes_of(p.rgba, p.width, p.height), how);
    const double ms =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    const blueprint::MapSet m = blueprint::pack(g);
    const std::pair<const char*, const std::vector<uint8_t>*> maps[] = {
        {"albedo", &m.colour}, {"normal", &m.normal}, {"orm", &m.orm}, {"height", &m.height}};
    std::vector<std::string> written;
    for (const auto& [word, rgba] : maps) {
      lab::Picture q;
      q.width = m.w, q.height = m.h, q.rgba = *rgba;
      const fs::path png = dir / (name + "_" + word + ".png");
      if (lab::write_png(png.string(), q))
        written.push_back(rel_path(repo, png));
      else
        o.findings.push_back(
            {Severity::error, "cannot write the map", rel_path(repo, png), "check --out"});
    }
    o.written.insert(o.written.end(), written.begin(), written.end());
    const std::string kind(blueprint::kind_name(g.kind));
    o.text.append(name).append(": ").append(kind).append(", ");
    o.text.append(size_text(p.width, p.height)).append(" to ").append(size_text(m.w, m.h));
    o.text.append(" in ").append(core::num::to_fixed(ms, 0)).append(" ms\n");
    grown.push_back(json_obj({{"texture", json_str(name)},
                              {"material", json_str(kind)},
                              {"width", json_num(static_cast<long long>(m.w))},
                              {"height", json_num(static_cast<long long>(m.h))},
                              {"files", json_strs(written)}}));
  }
  o.result = json_arr(grown);
  o.summary =
      std::to_string(grown.size()) + " of " + std::to_string(files.size()) + " textures grown";
  o.next = "look at them lit: make lab LAB=blueprint-truth ARGS=\"--files=<a.png>,<b.png>\"";
  return o;
}

}  // namespace ge::cli
