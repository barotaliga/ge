// The studio of a film's pages (movie_studio.hpp).
//
// ge:summary Defines page_map and ModelSpans: the studio's room written, models measured
// ge:keywords movie page studio page_map write_bsp model-spans
// ge:skill movie shooter bsp
// ge:test tests/shooters_edge_movie_set_test.cpp
#include "shooters_edge/client/movie/movie_studio.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

#include "bsp/write.hpp"
#include "shooters_edge/client/figures/guest_model.hpp"

namespace shooters_edge::client {

namespace {

// 0..255 on every wall and floor: a figure is lit by what it stands over.
constexpr int kEven = 150;

// Each record of `size` bytes in lump `lump` of a map of the second or the third family.
template <class F>
void each_of(std::vector<uint8_t>& bytes, size_t lump, size_t size, F&& change) {
  uint32_t at[2] = {};  // where it is and how long
  std::memcpy(at, bytes.data() + 8 + lump * 8, sizeof at);
  for (size_t i = at[0]; i + size <= size_t{at[0]} + at[1]; i += size) change(bytes.data() + i);
}

}  // namespace

std::unique_ptr<LoadedMap> page_map(ge::bsp::Family family, const std::string& name,
                                    std::string& error) {
  ge::bsp::Fixture studio;
  // Wide and deep enough for a figure a twentieth of the picture tall, at any place on it (but the
  // third family's faces hold no more light than this side of 2048 units).
  const bool third = family == ge::bsp::Family::v46;
  const int wide = third ? 1000 : 2048, deep = third ? 1968 : 4096;
  studio.rooms.push_back({.name = "studio",
                          .min = {-wide, third ? -32 : -256, third ? -1000 : -1024},
                          .max = {wide, deep, third ? 1000 : 1024},
                          .floor = "studio",
                          .wall = "studio",
                          .ceiling = "studio"});
  studio.message = "studio";
  studio.ambient = kEven;
  std::vector<uint8_t> bytes;
  if (!ge::bsp::write_bsp(studio, family, &bytes, &error)) return nullptr;
  // The studio is all there is. The second family's light on a figure is read off the faces its
  // tree's planes name, and the fixture names none: every plane has all of them. The third family's
  // faces are smaller, so whoever stands past its walls is seen as inside it, and it is said to
  // reach as far as the others' (the picture's far end is taken from it).
  if (family == ge::bsp::Family::v38)
    each_of(bytes, 4, 28, [&](uint8_t* node) {
      const uint16_t faces[2] = {0, 6};
      std::memcpy(node + 24, faces, sizeof faces);
    });
  if (third)
    each_of(bytes, 4, 48, [](uint8_t* leaf) {
      const int32_t seen = 0, far = 4096;
      std::memcpy(leaf, &seen, sizeof seen);
      std::memcpy(leaf + 24, &far, sizeof far);
    });
  return map_from_bytes(bytes, name, error);
}

ModelSpan ModelSpans::read(const std::string& model, size_t frame) const {
  OpenedModel read;
  std::string why;
  if (!(names_guest(model) ? open_guest_model(files_, model, read, why)
                           : game_.open_model(game_, files_, model, read, why)) ||
      read.form != ge::classic::content::ModelForm::morph || read.morph.frames.empty())
    return {};
  const ge::morph::Frame& f = read.morph.frames[std::min(frame, read.morph.frames.size() - 1)];
  ModelSpan s{f.min[2], f.max[2]};
  return s.tall() > 0 ? s : ModelSpan{};
}

ModelSpan ModelSpans::of(const ReadCast& cast, const std::string& figure,
                         const std::string& model) {
  const FilmFigure* const f = cast.cast.figure(figure);
  const std::string& key = f != nullptr ? f->name : model;
  if (key.empty()) return {};
  if (f != nullptr && f->home.empty() && cast.cast.read != nullptr)
    return {f->lo.z, f->hi.z};  // one of parts stands in its box
  if (const auto it = known_.find(key); it != known_.end()) return it->second;
  size_t frame = 0;
  if (f != nullptr)
    if (const std::vector<FilmClip>& clips =
            cast.clips[static_cast<size_t>(f - cast.cast.figures.data())];
        !clips.empty()) {
      const auto idle = std::find_if(clips.begin(), clips.end(), [&](const FilmClip& c) {
        return f->idle.empty() ? c.name.rfind("stand", 0) == 0 : c.name == f->idle;
      });
      frame = static_cast<size_t>((idle != clips.end() ? *idle : clips.front()).first);
    }
  return known_[key] = read(f == nullptr      ? model
                            : f->home.empty() ? f->model
                                              : guest_model(f->home, {}, f->model),
                            frame);
}

}  // namespace shooters_edge::client
