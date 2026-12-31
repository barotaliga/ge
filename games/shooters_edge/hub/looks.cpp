// A game's look for the hub's pages read from its packs (looks.hpp).
//
// ge:summary A hub look's pictures read out of a game's packs: wad, palette and full-colour ones
// ge:keywords hub skin hub_skin hub_picture wad lmp palette console-background tile letters
// ge:skill net classic
// ge:test tests/shooters_edge_hub_looks_test.cpp
#include "shooters_edge/hub/looks.hpp"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <span>
#include <vector>

#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/client/hud/hub_board.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/hub/cards.hpp"
#include "vfs/palette.hpp"
#include "vfs/wad.hpp"

namespace shooters_edge::hub {

namespace cl = shooters_edge::client;

namespace {

// An indexed picture in the game's palette.
bool indexed_picture(const cl::SearchPath& files, std::span<const uint8_t> bytes,
                     ge::hub::CardPicture& out) {
  std::vector<uint8_t> store;
  std::string ignored;
  ge::vfs::Palette pal;
  ge::vfs::IndexedPicture p;
  if (bytes.empty() || !ge::vfs::read_picture(bytes, &p, &ignored) ||
      !ge::vfs::read_palette(cl::find_file(files, "gfx/palette.lmp", store), &pal, &ignored))
    return false;
  out.width = p.width;
  out.height = p.height;
  out.rgba.clear();
  out.rgba.reserve(p.indices.size() * 4);
  for (const uint8_t i : p.indices) {
    const uint8_t* c = pal.rgb.data() + size_t{i} * 3;
    out.rgba.insert(out.rgba.end(), {c[0], c[1], c[2], 255});
  }
  return true;
}

// `over`'s light added to `under`'s, pixel for pixel; nothing when their sizes differ.
void add_light(ge::hub::CardPicture& under, const ge::hub::CardPicture& over) {
  if (under.width != over.width || under.height != over.height) return;
  for (size_t i = 0; i < under.rgba.size(); i++)
    if (i % 4 != 3) under.rgba[i] = uint8_t(std::min(255, under.rgba[i] + over.rgba[i]));
}

void brighten(ge::hub::CardPicture& p, float gain) {
  if (gain == 1) return;
  for (size_t i = 0; i < p.rgba.size(); i++)
    if (i % 4 != 3) p.rgba[i] = uint8_t(std::min(255L, std::lround(float(p.rgba[i]) * gain)));
}

// A picture that covers what is under it: the page's ground is behind the look, never through it.
void cover(ge::hub::CardPicture& p) {
  for (size_t i = 3; i < p.rgba.size(); i += 4) p.rgba[i] = 255;
}

// What each game's scoreboard needs of its packs, kept from the look's one reading.
struct Boards {
  std::mutex lock;
  std::map<std::string, cl::HubBoardArt, std::less<>> art;
};
Boards& boards() {
  static Boards b;
  return b;
}

const cl::HubBoard* board_of(std::string_view game) {
  const auto* g = shooters_edge::profiles::find_game(game);
  return g == nullptr ? nullptr : cl::adapter_of(*g).hub_board;
}

void read_board(std::string_view content, cl::SearchPath& files, std::string_view game,
                ge::hub::GameSkin& out) {
  const cl::HubBoard* board = board_of(game);
  if (board == nullptr) return;
  cl::HubBoardArt art;
  std::vector<uint8_t> store;
  std::string ignored;
  if (ge::vfs::Palette pal;
      ge::vfs::read_palette(cl::find_file(files, "gfx/palette.lmp", store), &pal, &ignored))
    std::copy_n(pal.rgb.begin(), art.palette.size(), art.palette.begin());
  std::optional<bool> more;  // the modes' folder mounted: asked once a picture is missing
  for (const cl::HubBoardPicture& p : board->pictures) {
    ge::hub::CardPicture picture;
    if (!hub_picture(files, p.file, picture)) {
      if (!more) more = add_hub_modes(content, game, files);
      if (!*more || !hub_picture(files, p.file, picture)) continue;
    }
    art.pictures[std::string(p.name)] = {static_cast<float>(picture.width),
                                         static_cast<float>(picture.height)};
    out.pictures[std::string(p.name)] = std::move(picture);
  }
  Boards& kept = boards();
  const std::lock_guard hold(kept.lock);
  kept.art[std::string(game)] = std::move(art);
}

}  // namespace

const HubLook* hub_look(std::string_view game) {
  for (const HubLook& l : kHubLooks)
    if (l.game == game) return &l;
  return nullptr;
}

bool hub_picture(const cl::SearchPath& files, std::string_view name, ge::hub::CardPicture& out) {
  if (name.empty()) return false;
  std::vector<uint8_t> store;
  if (const size_t in = name.find(".wad:"); in != std::string_view::npos) {
    const std::span<const uint8_t> bytes =
        cl::find_file(files, std::string(name.substr(0, in + 4)), store);
    ge::vfs::Wad wad;
    std::string ignored;
    if (bytes.empty() || !ge::vfs::read_wad(bytes, &wad, &ignored)) return false;
    const ge::vfs::WadEntry* e = ge::vfs::wad_find(wad, name.substr(in + 5));
    return e != nullptr && indexed_picture(files, ge::vfs::wad_lump(bytes, *e), out);
  }
  if (name.ends_with(".lmp"))
    return indexed_picture(files, cl::find_file(files, std::string(name), store), out);
  auto image = ge::classic::content::open_picture(files, name);
  if (!image) return false;
  out.width = image->width;
  out.height = image->height;
  out.rgba = std::move(image->rgba);
  return true;
}

bool hub_skin(std::string_view content, std::string_view game, ge::hub::GameSkin& out,
              std::string& error) {
  const HubLook* look = hub_look(game);
  if (look == nullptr) {
    error = "'" + std::string(game) + "' has no look of its own (hub/looks.hpp's kHubLooks)";
    return false;
  }
  cl::SearchPath files;
  ge::hub::CardLook board;
  if (!open_hub_content(content, game, files, error) || !hub_card_look(content, game, board, error))
    return false;
  out.name = look->name;
  out.letters = std::move(board.charset);
  brighten(out.letters, look->letters_gain);
  out.tint = look->letters_shape;
  out.spacing = look->letters_close;
  if (hub_picture(files, look->banner, out.banner)) {
    ge::hub::CardPicture over;
    if (hub_picture(files, look->banner_over, over)) add_light(out.banner, over);
    brighten(out.banner, look->pictures_gain);
    cover(out.banner);
  }
  if (look->tile == look->banner) {
    out.tile = out.banner;
  } else if (hub_picture(files, look->tile, out.tile)) {
    brighten(out.tile, look->pictures_gain);
    cover(out.tile);
  }
  out.banner_tiles = look->banner_tiles;
  out.smooth = look->smooth;
  out.ground = look->ground;
  out.panel = look->panel;
  out.ink = look->ink;
  out.dim = look->dim;
  out.line = look->line;
  out.accent = look->accent;
  read_board(content, files, game, out);
  return true;
}

namespace {

// The cache's copy of the pack's `file` in place of `picture`, the pack's own.
bool fine_picture(const std::filesystem::path& dir, std::string_view file,
                  ge::hub::CardPicture& picture) {
  const size_t lump = file.find(".wad:");
  const std::string_view name =
      lump != std::string_view::npos ? file.substr(lump + 5) : file.substr(0, file.rfind('.'));
  ge::assets::Image big;
  if (picture.width <= 0 || picture.height <= 0 ||
      ge::classic::cached_picture(dir, name, uint32_t(picture.width), uint32_t(picture.height),
                                  &big) == 0)
    return false;
  picture = {big.width, big.height, std::move(big.rgba)};
  return true;
}

}  // namespace

void fine_pictures(const cl::SearchPath& files, std::string_view game,
                   const std::filesystem::path& dir, ge::hub::GameSkin& skin) {
  const HubLook* look = hub_look(game);
  if (dir.empty() || look == nullptr) return;
  if (const cl::HubBoard* board = board_of(game))
    for (const cl::HubBoardPicture& p : board->pictures)
      if (const auto it = skin.pictures.find(p.name); it != skin.pictures.end())
        fine_picture(dir, p.file, it->second);
  // The banner is made of the pack's again, as the plain one was, each part large.
  ge::hub::CardPicture banner, over;
  if (!hub_picture(files, look->banner, banner) || !fine_picture(dir, look->banner, banner)) return;
  if (hub_picture(files, look->banner_over, over) && fine_picture(dir, look->banner_over, over))
    add_light(banner, over);
  brighten(banner, look->pictures_gain);
  cover(banner);
  skin.banner = std::move(banner);
}

bool hub_board(std::string_view game, const ge::net::Status& s, ge::hub::BoardSheet& out) {
  const cl::HubBoard* board = board_of(game);
  if (board == nullptr) return false;
  Boards& kept = boards();
  const std::lock_guard hold(kept.lock);
  const auto art = kept.art.find(game);
  if (art == kept.art.end() || !board->layout(s, art->second, out)) return false;
  if (!board->letters.empty())
    for (ge::hub::BoardItem& i : out.items)
      if (i.kind == ge::hub::BoardItem::Kind::letters && i.sheet.empty()) i.sheet = board->letters;
  return true;
}

}  // namespace shooters_edge::hub
