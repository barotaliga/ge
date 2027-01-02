// WHERE A FILM PAGE'S FIGURES STAND (docs/movies.md § Pages, titles and transitions): a room of our
// own in the family of the game's maps, with one even light in it and nobody but the page's own;
// and how tall what stands there is, so a page can say its size as a share of the picture.
//
// ge:summary The studio map a film page's figures stand in, and how tall a figure or a model stands
// ge:keywords movie page title-page studio page_map model-spans even-light tall model-height
// ge:skill movie shooter bsp
// ge:test tests/shooters_edge_movie_set_test.cpp
#pragma once

#include <map>
#include <memory>
#include <string>

#include "bsp/map.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/movie/movie_set.hpp"

namespace shooters_edge::client {

// The page's camera is at the map's origin and looks along +y. Null with the reason.
std::unique_ptr<LoadedMap> page_map(ge::bsp::Family family, const std::string& name,
                                    std::string& error);

// A standing model's lowest and highest point about its place, units.
struct ModelSpan {
  float low = -24, high = 32;  // a player's box, where nothing says
  float tall() const { return high - low; }
};

class ModelSpans {
 public:
  ModelSpans(const SearchPath& files, const GameAdapter& game) : files_(files), game_(game) {}
  // A figure of `cast` as it stands idle; else the model `model`.
  ModelSpan of(const ReadCast& cast, const std::string& figure, const std::string& model);

 private:
  ModelSpan read(const std::string& model, size_t frame) const;
  const SearchPath& files_;
  const GameAdapter& game_;
  std::map<std::string, ModelSpan> known_;
};

}  // namespace shooters_edge::client
