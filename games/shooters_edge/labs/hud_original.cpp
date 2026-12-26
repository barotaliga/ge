// The original's HUD moments read, and ours scored beside them (hud_original.hpp).
//
// ge:summary HUD labs' original: the moments' files read, ours pictured beside each and tabled
// ge:keywords lab hud original hud_moments HudHeld apart strip refdef png flat-json
// ge:skill classic-compare labs ui
#include "shooters_edge/labs/hud_original.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <system_error>
#include <utility>

#include "assets/image.hpp"
#include "core/num_text.hpp"
#include "lab/diff.hpp"

namespace ge::classic::labs {

namespace {

namespace fs = std::filesystem;

std::string slurp(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::optional<lab::Picture> picture_at(const fs::path& path) {
  const std::string bytes = slurp(path);
  std::optional<assets::Image> img =
      assets::decode_png({reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size()});
  if (!img) return std::nullopt;
  return lab::Picture{img->width, img->height, std::move(img->rgba)};
}

}  // namespace

double HudMoment::number(std::string_view key, double fallback) const {
  const auto it = state.find("state." + std::string(key));
  return it != state.end() ? it->second.number : fallback;
}

std::string HudMoment::text(std::string_view key) const {
  const auto it = state.find("state." + std::string(key));
  return it != state.end() ? it->second.text : std::string();
}

std::vector<HudMoment> hud_moments(lab::Lab& lab, const std::string& folder) {
  static constexpr const char* kAgain =
      "next: take the original's pictures with games/shooters_edge/labs/original_hud.sh";
  std::vector<fs::path> files;
  std::error_code ec;
  for (const fs::directory_entry& e : fs::directory_iterator(folder, ec))
    if (e.path().extension() == ".json") files.push_back(e.path());
  std::sort(files.begin(), files.end());
  if (files.empty()) lab.fail("no moment of the original in " + folder, kAgain);
  std::vector<HudMoment> out;
  for (const fs::path& file : files) {
    HudMoment m;
    m.name = file.stem().string();
    std::string error;
    if (!core::read_flat(slurp(file), m.state, error, true)) {
      lab.fail(file.string() + " is not a state: " + error, kAgain);
      continue;
    }
    const auto beside = [&](const std::string& end) { return file.parent_path() / (m.name + end); };
    std::optional<lab::Picture> frame = picture_at(beside(".png"));
    if (!frame) {
      lab.fail(beside(".png").string() + " is not a picture", kAgain);
      continue;
    }
    m.original = std::move(*frame);
    m.strip = m.original.height;
    if (std::optional<lab::Picture> bare = picture_at(beside("-bare.png"));
        bare && bare->rgba.size() == m.original.rgba.size()) {
      m.bare = std::move(*bare);
    } else {
      m.bare = m.original;
      const int under = int(m.number("refdef.1") + m.number("refdef.3", m.original.height));
      m.strip = std::clamp(under, 0, m.original.height);
      for (int y = m.strip; y < m.original.height; y++)
        for (int x = 0; x < m.original.width; x++)
          for (size_t k = 0; k < 3; k++)
            m.bare.rgba[(size_t(y) * size_t(m.original.width) + size_t(x)) * 4 + k] = 0;
    }
    std::ifstream lines(beside(".cmds"));
    for (std::string line; std::getline(lines, line);)
      if (!line.empty()) m.lines.push_back(line);
    out.push_back(std::move(m));
  }
  return out;
}

void tint_drawn(const HudMoment& m, const double rgba[4], lab::Picture& ours) {
  for (size_t i = 0; i + 3 < ours.rgba.size(); i += 4) {
    const uint8_t* under = &m.bare.rgba[i];
    uint8_t* px = &ours.rgba[i];
    const bool view = i / 4 < size_t(m.strip) * size_t(m.original.width);
    if (view && px[0] == under[0] && px[1] == under[1] && px[2] == under[2]) continue;
    for (int c = 0; c < 3; ++c)
      px[c] = static_cast<uint8_t>(px[c] + (rgba[c] * 255 - px[c]) * rgba[3] + 0.5);
  }
}

void HudHeld::hold(const HudMoment& m, const lab::Picture& ours, std::string_view known) {
  if (ours.width != m.original.width || ours.height != m.original.height)
    return lab_.fail(m.name + ": ours is not the size of the original's frame",
                     "next: draw it over the moment's `bare` picture");
  lab::Picture apart;
  const HudFit fit = hud_fit(m.original, m.bare, ours, &apart);
  const int w = ours.width, h = ours.height;
  lab::Picture side = lab::create_picture(w * 3 + 8, h, {255, 255, 255});
  lab::blit(side, m.original, 0, 0);
  lab::blit(side, ours, w + 4, 0);
  lab::blit(side, apart, 2 * w + 8, 0);
  const auto two = [](double v) { return core::num::to_fixed(v, 2); };
  const std::string id = "original-" + m.name;
  lab_.shot(
      {id,
       game_ + "'s own status bar and ours: " + m.name,
       "The original's frame, ours drawn from its state over the same view, and where the two "
       "part: black within 4 levels of 255, amber within 16, red beyond, grey the view." +
           (known.empty() ? std::string() : " " + std::string(known)),
       "the third picture black wherever a bar is",
       {{"moment", m.name}, {"within 4", two(fit.within4) + "%"}, {"mean", two(fit.mean)}}},
      side, lab::Det::measured);
  lab_.metric(id + ".within-4", fit.within4, "%", lab::Det::measured);
  lab_.metric(id + ".mean", fit.mean, "levels", lab::Det::measured);
  lab_.metric(id + ".frame-mean", lab::diff_pictures(m.original, ours, nullptr, {}).all.mean,
              "levels", lab::Det::measured);
  rows_.push_back({m.name, fit});
}

void HudHeld::finish() {
  std::stable_sort(rows_.begin(), rows_.end(),
                   [](const Row& a, const Row& b) { return a.fit.within4 < b.fit.within4; });
  lab::LabTable table{"Ours held to " + game_ + "'s own, over the HUD's own pixels, worst first",
                      {"moment", "pixels", "within 4 levels, %", "within 16, %", "mean, levels",
                       "off by more than 16 inside"},
                      {}};
  for (const Row& r : rows_) {
    const HudFit& f = r.fit;
    table.rows.push_back({r.name, std::to_string(f.pixels), core::num::to_fixed(f.within4, 2),
                          core::num::to_fixed(f.within16, 2), core::num::to_fixed(f.mean, 2),
                          f.right > f.left
                              ? std::to_string(f.left) + "," + std::to_string(f.top) + " to " +
                                    std::to_string(f.right) + "," + std::to_string(f.bottom)
                              : "nothing"});
  }
  lab_.table(std::move(table), lab::Det::measured);
}

}  // namespace ge::classic::labs
