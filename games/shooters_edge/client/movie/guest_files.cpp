// Other games' files that came with a film (guest_files.hpp).
//
// ge:summary Defines mix_guests: each guest's folder of the page's pack mounted as its game's own
// ge:keywords guest-files mix_guests film web page mixed-games
// ge:skill movie net
// ge:test tests/shooters_edge_guest_files_test.cpp
#include "shooters_edge/client/movie/guest_files.hpp"

#include <cstdint>
#include <utility>

#include "shooters_edge/classic/content/profile.hpp"
#include "vfs/write_archive.hpp"

namespace shooters_edge::client {

bool mix_guests(const SearchPath& page, std::string_view played,
                std::string (*prefix)(std::string_view game), SearchPath& out,
                std::vector<KnownGame>& guests, std::string& error) {
  guests.clear();
  out = page;
  const std::vector<ge::vfs::Listed> all = ge::vfs::list(page.vfs);
  std::vector<std::vector<uint8_t>> packs;
  for (const ge::classic::content::Profile& p : ge::classic::content::kProfiles) {
    if (p.id == played) continue;
    const std::string under = prefix(p.id);
    std::vector<std::pair<std::string, std::vector<uint8_t>>> files;
    for (const ge::vfs::Listed& l : all) {
      if (!l.name.starts_with(under)) continue;
      files.emplace_back(l.name.substr(under.size()), std::vector<uint8_t>());
      if (!ge::vfs::read(page.vfs, l.ref, &files.back().second, &error)) return false;
    }
    if (files.empty()) continue;
    if (!ge::vfs::write_archive(files, &packs.emplace_back(), &error)) return false;
    KnownGame g;
    g.id = std::string(p.id);
    guests.push_back(std::move(g));
  }
  if (guests.empty()) return true;
  // The first guest's over the others', as open_remix lays them (remix_entities.cpp).
  out.vfs = {};
  for (size_t i = 0; i < guests.size(); i++) {
    const size_t at = (i + 1) % guests.size();
    if (!add_archive(out, guests[at].id + ".pak", std::move(packs[at]), error)) return false;
  }
  out.guest_sources = out.vfs.sources.size();
  for (const ge::vfs::Source& s : page.vfs.sources)
    if (!ge::vfs::add_archive(&out.vfs, s.path, s.bytes, s.game, &error)) return false;
  return true;
}

}  // namespace shooters_edge::client
