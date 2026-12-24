// The living light's lamps, its worker and the hand over to the renderer (world_living.hpp).
//
// ge:summary Defines the window's living light: living_input, start_living, step_living
// ge:keywords r_living r_living_mood living-light worker lamps light-style sourced
// ge:skill brush shooter
// ge:test tests/shooters_edge_living_test.cpp
#include "shooters_edge/client/world_living.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <exception>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "brush/app/bsp_living.hpp"
#include "brush/app/draw_data.hpp"
#include "brush/living_lamps.hpp"
#include "core/output.hpp"
#include "gpu/pipeline_cache.hpp"
#include "prof/zones.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "vfs/zstd.hpp"

namespace shooters_edge::client {

namespace gb = ge::brush;

namespace {

double now_ms() {
  return std::chrono::duration<double, std::milli>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

// The fields kept between runs, in the player's cache folder under living/, the oldest dropped past
// kFieldCap. Packed fast: a field is small and alike, and the player waits for it.
constexpr uint64_t kFieldCap = uint64_t{1} << 30;

// Whether the light can be worked out beside the game.
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
constexpr bool kHasThreads = false;
#else
constexpr bool kHasThreads = true;
#endif

gb::FieldStore field_store() {
  const std::filesystem::path root = ge::classic::default_cache_root();
  if (root.empty()) return {};
  auto blobs = std::make_shared<ge::gpu::BlobStore>(root / "living", kFieldCap);
  gb::FieldStore out;
  out.read = [blobs](const std::string& key, std::vector<uint8_t>* bytes) {
    const auto name = std::as_bytes(std::span(key));
    std::vector<uint8_t> packed(blobs->find(name));
    if (packed.empty() || !blobs->load(name, std::as_writable_bytes(std::span(packed))))
      return false;
    bool cut = false;
    std::string why;
    return ge::vfs::zstd_unpack(packed, *bytes, cut, why) && !cut;
  };
  out.write = [blobs](const std::string& key, std::span<const uint8_t> bytes) {
    const std::vector<uint8_t> packed = ge::vfs::zstd_pack(bytes, {.level = 3});
    blobs->store(std::as_bytes(std::span(key)), std::as_bytes(std::span(packed)));
  };
  return out;
}

}  // namespace

std::optional<gb::LivingInput> living_input(const gb::app::Scene& scene,
                                            const gb::MaterialLights* lights,
                                            const std::optional<ge::bake::SkyDome>& dome) {
  gb::LivingInput in = gb::living_lamps(scene.map, gb::app::texture_means(scene),
                                        gb::app::atlas_glows(scene), lights, dome);
  const float* sky = in.light.sky;
  if (in.light.lights.empty() && !in.dome && !(sky[0] + sky[1] + sky[2] > 0)) return std::nullopt;
  return in;
}

gb::MaterialLights living_materials(const gb::Map& map, const gb::MaterialBook& book,
                                    const SearchPath& files) {
  return gb::material_lights(map, book, [&files](std::string_view name, double mean[3]) {
    if (name.empty()) return false;
    const std::optional<ge::assets::Image> pic = ge::classic::content::open_picture(files, name);
    if (!pic || pic->rgba.size() < 4) return false;
    double sum[3] = {0, 0, 0};
    for (size_t i = 0; i + 3 < pic->rgba.size(); i += 4)
      for (size_t k = 0; k < 3; k++) sum[k] += pic->rgba[i + k];
    const size_t pixels = pic->rgba.size() / 4;
    for (int k = 0; k < 3; k++) mean[k] = sum[k] / 255 / double(pixels);
    return true;
  });
}

gb::MaterialLights living_skies(const gb::Map& map, std::span<const gb::MapPicture> pictures,
                                std::span<const uint8_t> palette) {
  gb::MaterialLights out;
  out.by_texture.resize(map.textures.size());
  for (size_t t = 0; t < map.textures.size() && t < pictures.size(); t++) {
    const gb::MapPicture& p = pictures[t];
    if (!map.textures[t].sky) continue;
    double sum[3] = {0, 0, 0}, n = 0;
    for (size_t i = 0; i + 3 < p.rgba.size(); i += 4, n++)
      for (size_t k = 0; k < 3; k++) sum[k] += p.rgba[i + k];
    for (size_t i = 0;
         n == 0 && p.level[0] != nullptr && palette.size() >= 768 && i < size_t{p.width} * p.height;
         i++)
      for (size_t k = 0; k < 3; k++) sum[k] += palette[size_t{p.level[0][i]} * 3 + k];
    const double top = std::max({sum[0], sum[1], sum[2]});
    gb::SurfaceLight& sl = out.by_texture[t];
    sl.sky = true;
    for (int k = 0; k < 3; k++) sl.colour[k] = top > 0 ? sum[k] / top : 1;
  }
  return out;
}

namespace {
constexpr int32_t kPaintedVersion = 47;  // the maps that keep their painted light by default
constexpr int32_t kDarkSkyVersion = 47;  // and whose open ground is painted dark
}  // namespace

LivingLook living_look(const gb::Map& map, const ge::classic::look::Picture& picture) {
  LivingLook look;
  if (map.family == gb::Family::v38)
    look = {.learn = 0.03, .mood = 1, .bright = 3, .dark = 2, .fog = 0.35, .sky = 40};
  if (map.family == gb::Family::v46)
    look = {.learn = 0.03, .mood = 1, .bright = 2.6, .dark = 0.7, .fog = 0.35, .sky = 46};
  if (map.version == kDarkSkyVersion) look.sky = 5;
  if (picture.living_mood >= 0) look.mood = picture.living_mood;
  if (picture.living_bright > 0) look.bright = picture.living_bright;
  if (picture.living_dark >= 0) look.dark = picture.living_dark;
  return look;
}

void fog_tint(const LivingLook& look, const double colour[3], double tint[3]) {
  constexpr double kOwnHue = 0.6;  // the rest is the light as it comes
  const double top = std::max({colour[0], colour[1], colour[2]});
  for (int k = 0; k < 3; k++)
    tint[k] = look.fog * (1 - kOwnHue + kOwnHue * (top > 0 ? colour[k] / top : 1));
}

void waiting_fog(const double light[3], const double tint[3], double colour[3]) {
  for (int k = 0; k < 3; k++) colour[k] = std::min(colour[k], std::max(light[k], 0.0) * tint[k]);
}

namespace {
bool wanted(ge::classic::look::Look look, int32_t version,
            const ge::classic::look::Picture& picture) {
  if (look != ge::classic::look::Look::modern || picture.raytrace > 0.5) return false;
  return picture.living < 0 ? version != kPaintedVersion : picture.living > 0.5;
}
}  // namespace

bool living_wanted(ge::classic::look::Look look, const gb::Map& map,
                   const ge::classic::look::Picture& picture) {
  return wanted(look, map.version, picture);
}

bool living_wanted(ge::classic::look::Look look, std::span<const uint8_t> map_file,
                   const ge::classic::look::Picture& picture) {
  // Four letters, then the version; the first family's files start with the version itself.
  int32_t version = 0;
  if (map_file.size() >= 8 && std::memcmp(map_file.data(), "IBSP", 4) == 0)
    std::memcpy(&version, map_file.data() + 4, sizeof version);
  return wanted(look, version, picture);
}

void start_living(Living& living, const gb::app::Scene& scene, const LivingLook& look,
                  const LivingSky& sky) {
  living.mood = look.mood;
  living.domed = sky.ours;
  if (!kHasThreads) {  // minutes of work would hold the picture still
    living.unlit = true;
    return;
  }
  const auto keeps_painted = [&scene](const std::string& why) {
    ge::core::output::status("shooters_edge: " + scene.name + " keeps its painted light: " + why);
  };
  std::optional<ge::bake::SkyDome> dome;
  if (sky.ours && sky.dome) dome = sky.dome();
  const auto work = [&scene, &living, look, dome,
                     keeps_painted]() -> std::shared_ptr<const gb::LivingLight> {
    GE_ZONE("load.living");
    try {
      const std::optional<gb::LivingInput> in =
          living_input(scene, living.lights ? &*living.lights : nullptr, dome);
      if (!in) {
        keeps_painted("it has no lamp or sky r_living knows");
        return nullptr;
      }
      ge::relight::Spec spec;
      spec.mood = look.mood;
      spec.learn = look.learn;
      spec.stop = &living.stop;
      const double from = now_ms();
      const gb::FieldStore store = field_store();
      double drafted = 0;
      const auto draft = [&living, &drafted, from](gb::LivingLight rough) {
        drafted = now_ms() - from;
        auto held = std::make_shared<const gb::LivingLight>(std::move(rough));
        const std::scoped_lock lock(living.draft_lock);
        living.draft = std::move(held);
      };
      auto light = std::make_shared<const gb::LivingLight>(
          gb::living_light(scene.map, *in, spec, now_ms, store.read ? &store : nullptr, draft));
      if (living.stop) return nullptr;  // the map has gone, or another light is asked for
      ge::core::output::status(
          "shooters_edge: the living light of " + scene.name + ": " +
          std::to_string(in->light.lights.size()) + " lamps, " +
          std::to_string(light->field.tiles.size()) +
          (light->kept ? " tiles, read from the cache in " : " tiles, worked out in ") +
          std::to_string(std::lround(now_ms() - from)) + " ms" +
          (light->kept ? "" : ", a rough one in " + std::to_string(std::lround(drafted)) + " ms"));
      return light;
    } catch (const std::exception& e) {
      keeps_painted(std::string("the light of its lamps was not worked out (") + e.what() + ")");
      return nullptr;
    }
  };
  try {
    living.job = std::async(std::launch::async, work);
  } catch (const std::system_error& e) {
    keeps_painted(std::string("no thread to work its lamps' light out on (") + e.what() + ")");
    living.unlit = true;
  }
}

// The light being worked out is not wanted any more: told to stop, it does within a few hundredths
// of a second.
static void drop_job(Living& living) {
  if (living.job.valid()) {
    living.stop = true;
    living.job.wait();
    living.job = {};
    living.stop = false;
  }
  const std::scoped_lock lock(living.draft_lock);
  living.draft = nullptr;
}

void step_living(ge::gpu::Device& d, Living& living, gb::app::BspDraw& bsp,
                 const gb::app::Scene& scene, const LivingLook& look, const LivingSky& sky,
                 gb::app::Options& o) {
  living.asked = o.living && !living.unlit;
  if (!living.asked) {
    o.living = false;
    return;
  }
  if (living.mood != look.mood || living.domed != sky.ours) {
    drop_job(living);
    if (living.mood != look.mood)
      living.shown = living.other = nullptr;
    else
      std::swap(living.shown, living.other);
    living.domed = sky.ours;
    if (living.shown == nullptr)
      start_living(living, scene, look, sky);
    else if (bsp.living && bsp.living->light != living.shown)
      gb::app::set_bsp_living(d, bsp, living.shown);
  }
  if (living.job.valid()) {
    if (living.job.wait_for(std::chrono::seconds(0)) == std::future_status::ready && bsp.living &&
        bsp.living->made) {
      if (std::shared_ptr<const gb::LivingLight> light = living.job.get()) {
        living.shown = light;
        gb::app::set_bsp_living(d, bsp, std::move(light));
      } else {
        living.unlit = true;
      }
      const std::scoped_lock lock(living.draft_lock);
      living.draft = nullptr;
    } else if (bsp.living && bsp.living->made) {
      std::shared_ptr<const gb::LivingLight> draft;
      {
        const std::scoped_lock lock(living.draft_lock);
        draft = std::exchange(living.draft, nullptr);
      }
      if (draft) gb::app::set_bsp_living(d, bsp, std::move(draft));
    }
  }
  o.living_bright *= look.bright;
  o.living_dark = look.dark;
  o.living_sky = sky.ours ? look.sky : 0;  // the light under the map's own sky is on its way
  o.living = gb::app::living_now(bsp, o);
  if (o.living) gb::app::living_options(o);
}

void wait_living(const Living& living) {
  if (living.job.valid()) living.job.wait();
}

}  // namespace shooters_edge::client
