// Another game's figure in a look of its own (guest_model.hpp).
//
// ge:summary Defines the guests' names in the model list and opens one through its own module
// ge:keywords guest-model guest_parts open_guest_model cross-game
// ge:skill shooter morph movie
// ge:test tests/shooters_edge_film_guests_test.cpp
#include "shooters_edge/client/figures/guest_model.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>

#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"

namespace shooters_edge::client {

namespace {

// A look's words hold no slash or comma of their own in the name.
std::string packed(std::string_view word) {
  std::string out(word);
  std::ranges::replace(out, '/', '+');
  std::erase(out, ',');
  return out;
}

std::string unpacked(std::string_view word) {
  std::string out(word);
  std::ranges::replace(out, '+', '/');
  return out;
}

// Where the file begins, past "guest/<game>/<look>/"; npos: no guest's name.
size_t file_at(std::string_view name) {
  if (!names_guest(name)) return std::string_view::npos;
  const size_t game = name.find('/', kGuestModels.size());
  const size_t look = game == std::string_view::npos ? game : name.find('/', game + 1);
  return look == std::string_view::npos ? look : look + 1;
}

}  // namespace

std::string guest_model(std::string_view game, const GuestLook& look, std::string_view file) {
  std::string out(kGuestModels);
  out.append(game).append("/").append(packed(look.skin)).append(",");
  out.append(packed(look.colours)).append(",").append(packed(look.held)).append("/");
  return out.append(file);
}

bool guest_parts(std::string_view name, std::string& game, GuestLook& look, std::string& file) {
  const size_t at = file_at(name);
  if (at == std::string_view::npos) return false;
  const std::string_view head = name.substr(kGuestModels.size(), at - 1 - kGuestModels.size());
  const size_t cut = head.find('/');
  game = head.substr(0, cut);
  std::string_view words = head.substr(cut + 1);
  std::array<std::string, 3> word;
  for (std::string& w : word) {
    const size_t comma = std::min(words.find(','), words.size());
    w = unpacked(words.substr(0, comma));
    words.remove_prefix(std::min(comma + 1, words.size()));
  }
  look = {.skin = word[0], .colours = word[1], .held = word[2]};
  file = name.substr(at);
  return true;
}

std::string_view guest_file(std::string_view name) {
  const size_t at = file_at(name);
  return at == std::string_view::npos ? name : name.substr(at);
}

bool player_file(std::string_view file) {
  return file == "progs/player.mdl" || file.starts_with("players/") ||
         file.starts_with("models/players/");
}

bool open_guest_model(const ge::classic::content::SearchPath& files, std::string_view name,
                      ge::classic::content::OpenedModel& out, std::string& error) {
  out = {};
  error.clear();
  std::string game, file;
  GuestLook look;
  if (!guest_parts(name, game, look, file)) return false;
  const ClientModule* const module = client_module(game);
  if (module == nullptr || module->adapter == nullptr) {
    error = "the game it is of is not in this build";
    return false;
  }
  if (module->open_guest != nullptr) return module->open_guest(files, look, file, out, error);
  const GameAdapter& own = module->adapter();
  return own.open_model(own, files, file, out, error);
}

void paint_guest(ge::classic::content::OpenedModel& out, std::span<const uint8_t> palette,
                 const std::array<uint8_t, 256>& worn) {
  if (palette.size() < 768) return;
  out.skins.resize(out.morph.skins.size());
  for (size_t s = 0; s < out.skins.size(); s++) {
    const ge::morph::Skin& painted = out.morph.skins[s];
    ge::assets::Image& picture = out.skins[s];
    if (picture.width > 0 || painted.indices.empty()) continue;  // the player's own picture
    picture.width = painted.width, picture.height = painted.height;
    picture.rgba.reserve(painted.indices.size() * 4);
    for (const uint8_t texel : painted.indices) {
      const auto rgb = palette.subspan(size_t{worn[texel]} * 3, 3);
      picture.rgba.insert(picture.rgba.end(), rgb.begin(), rgb.end());
      picture.rgba.push_back(255);
    }
    out.own_colours = true;
  }
}

bool guest_colours(const GuestLook& look, int& first, int& second) {
  if (look.colours.empty()) return false;
  char* rest = nullptr;
  first = static_cast<int>(std::strtol(look.colours.c_str(), &rest, 10));
  second = *rest != '\0' ? std::atoi(rest) : first;
  return true;
}

}  // namespace shooters_edge::client
