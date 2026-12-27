// THE LIGHTMAP STAGE: each map's light worked out again and written into the cache for the
// renderer to read in place of the map's own.
//
// `light_map` hands one read map to the rebake (`brush::rebake_map`, kits/brush/rebake.hpp: the
// baker in `engine/bake`) with each texture's mean colour (`texture_means`: the enhanced albedo
// when the textures stage made one, the pack's own pixels otherwise) and the map's light entities
// (`brush::map_bake_lights`), and writes `write_rebaked`'s bytes as `lightmaps/<map>.gerb`: the
// irradiance and its direction a luxel, and the light bounced alone, which the game adds under its
// live torches and lamps (bsp_draw.hpp's `rebake_bounce`).
//
// The first two families bake no sun and no open sky: the game draws both live, at the map's own
// hour, and a baked sky would light a night map by day. The 46 family's maps are lit as their
// compile lit them (`lights_46`: the entities, the faces whose material lights, the sky's light
// and its sun), since that family's sky is fixed and its own lightmaps hold it.
//
// ge:summary The lightmap stage: each map rebaked (bounce and direction) into the cache
// ge:keywords lightmap stage rebake light atlas cache map gerb bounce texture-means
// ge:skill classicenhance
// ge:test tests/shooters_edge_classicenhance_pipeline_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/image.hpp"
#include "brush/light_sources.hpp"
#include "brush/lights.hpp"
#include "brush/living_lamps.hpp"
#include "brush/map.hpp"
#include "brush/material.hpp"
#include "brush/rebake.hpp"
#include "core/side_work.hpp"
#include "shooters_edge/classic/content/files.hpp"

namespace ge::classicenhance {

// The stage's version: a rerun redoes the stage when it moves. 2: the rebake (GERB) in place of
// the map's own lightmaps packed into a picture. 3: the lights' fall-off kinds, `_color` and
// spots read (brush/lights.hpp), so the bright lights of a falling kind no longer blow it out.
// 4: a light's near limit (bake::Light::core), so a torch no longer blows out the wall it is on.
// 5: the 46 family's maps lit by their compile's rules (`lights_46`), not the first game's.
// 6: water lets the light through (a pool's floor lit as the room over it), not a solid face.
// 7: a second light a map, made from the sources the player sees (`<name>.src.gerb`,
// brush/light_sources.hpp: the fill lights handed to the nearest lamp, sky or glowing pool).
// 8: that light off a lamp let into a wall shines from its niche's mouth.
inline constexpr int kLightmapStageVersion = 8;

// Each of `map`'s textures' mean colour in linear light: the cache's enhanced albedo
// (`<cache>/textures/<name>/albedo.png`) where there is one, else the map's own pixels through
// `palette` (768 bytes; empty: none), else mid grey.
std::vector<std::array<float, 3>> texture_means(const brush::Map& map,
                                                const std::filesystem::path& cache,
                                                std::span<const uint8_t> palette);

// A picture's mean colour in linear light by its name (any ending, or none); false when there is
// no such picture.
using PictureMean = brush::PictureMean;

// The mean of a picture: the picture itself from `files` (null: none) as its bytes are stored, else
// the cache's enhanced albedo of its name (no ending) under `cache` in linear light.
PictureMean picture_means(const std::filesystem::path& cache,
                          const classic::content::SearchPath* files);

// A 46-family map's lights (brush::map46_bake_lights) from its materials: each texture's
// material's surface light (strength, piece size, sky) in the colour the compile gives it (the
// mean of its light picture, else its editor picture, else the picture of its own name, through
// `mean_of`; else white) scaled to a brightest channel of 1, and the sun
// of the first material that has one (the sky's, in the maps that have one).
brush::Map46Lights lights_46(const brush::Map& map, const brush::MaterialBook& book,
                             const PictureMean& mean_of);

// How finely and how long a map is rebaked.
struct LightmapOptions {
  double luxel_m = 0.25;  // the classic's are 0.4 m
  int samples = 64;       // gather rays a luxel a pass
  int bounces = 2;
  core::Leg leg;  // how far it is, and giving it up within a few luxels (core/side_work.hpp)
};

// The map's light rebaked and written to `dir` as `<name>.gerb`; false with the reason. `stats`
// (when set) gets the bake's counts and the file's size in bytes. `lights46` (when set) lights it
// in place of the map's light entities read the first game's way. `sourced` (when set): its light
// entities each where the sources the player sees put them (brush/light_sources.hpp, these
// textures' glows), written as `<name>.src.gerb`.
bool light_map(const brush::Map& map, const std::string& name, const std::filesystem::path& dir,
               std::span<const std::array<float, 3>> albedo, std::string* error,
               const LightmapOptions& options = {}, brush::Rebaked* out = nullptr,
               size_t* bytes = nullptr, const brush::Map46Lights* lights46 = nullptr,
               const std::vector<brush::TextureGlow>* sourced = nullptr);

// Whether a map is rebaked a second time from the sources the player sees: a map lit by its light
// entities (not the 46 family's, lit by its compile's own rules).
bool sourced_light(const brush::Map& map);

}  // namespace ge::classicenhance
