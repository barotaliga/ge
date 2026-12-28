// WHAT A PLAYER GIVES WITH A MODEL'S PICTURE, WORN BY THE MODEL: the pictures beside it (or made
// from it, own_maps_job.hpp) as the renderer's own for a skin, and laid on every material a game's
// things are drawn by, where those are materials of its scripts (the third family's games).
//
// A material is given its relief when its first stage is one picture that hides what is behind it
// (material_surface.hpp); one that begins with a reflection or lets the world through keeps the
// look its script gives it.
//
// ge:summary A player's bumps, shine and glow laid on the models of a game drawn by materials
// ge:keywords own-textures own-maps models skins materials relief luma normal-map wear_surface
// ge:keywords dress_things relief_pictures replacement-texture
// ge:skill classic brush shooter
// ge:test tests/shooters_edge_own_thing_maps_test.cpp
#pragma once

#include <string_view>

#include "assets/image.hpp"
#include "brush/app/material_scene.hpp"
#include "brush/surface_maps.hpp"
#include "shooters_edge/classic/content/files.hpp"

namespace shooters_edge::client {

// The relief of `maps` as the renderer reads a surface: the normals, and red open, green the
// roughness, blue no metal.
struct ReliefPictures {
  ge::assets::Image normal, surface;
};
ReliefPictures relief_pictures(const ge::brush::SurfaceMaps& maps);

// Every material things are drawn by in `scene` (`add_entity_material`'s so far) given the maps
// the player has for its picture, those he left out made (`lay_own_maps`). Called before the
// scene's draw is created. How many got some.
int dress_things(ge::brush::app::MaterialScene& scene,
                 const ge::classic::content::SearchPath& files, std::string_view map);

}  // namespace shooters_edge::client
