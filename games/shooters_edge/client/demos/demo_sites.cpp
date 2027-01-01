// Recordings on the net in the games' words (demo_sites.hpp).
//
// ge:summary A game's own archive as the engine's archive kind, and a site's reading for a game
// ge:keywords demo-sites site-reading archive-kind ranged-reads net-demos
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_sites_test.cpp
#include "shooters_edge/client/demos/demo_sites.hpp"

#include <cstdint>
#include <utility>

#include "shooters_edge/classic/content/recording_name.hpp"
#include "shooters_edge/client/demos/demo_archive.hpp"
#include "shooters_edge/client/module/client_module.hpp"

namespace shooters_edge::client {

namespace gr = ge::replay;

namespace {

constexpr uint64_t kMostDirectory = 64u << 20;
constexpr const char* kCut = "its bytes did not come";

// Two of an entry's numbers in one of the engine's.
uint64_t both(uint32_t a, uint32_t b) { return uint64_t{a} << 32 | b; }

bool list(const DemoArchive& of, const ge::vfs::BytesAt& from, uint64_t size,
          std::vector<gr::ArchivedRecording>& out, std::string& why) {
  std::vector<uint8_t> bytes(of.head_bytes);
  uint32_t dir = 0, count = 0;
  if (size < bytes.size() || !from(0, bytes)) return why = kCut, false;
  if (!of.head(bytes, dir, count, why)) return false;
  if (dir >= size || size - dir > kMostDirectory)
    return why = "its directory is outside the file or too large", false;
  bytes.resize(static_cast<size_t>(size - dir));
  if (!from(dir, bytes)) return why = kCut, false;
  std::vector<ArchiveEntry> entries;
  if (!of.directory(bytes, count, size, entries, why)) return false;
  for (ArchiveEntry& e : entries) {
    if (!e.file || e.packed == 0) continue;
    gr::ArchivedRecording r;
    r.name = std::move(e.name);
    r.bytes = e.size;
    r.own = {both(e.data, e.packed), both(e.size, e.kind), both(e.middle, e.check), 0};
    out.push_back(std::move(r));
  }
  return true;
}

bool take(const DemoArchive& of, const ge::vfs::BytesAt& from, uint64_t size,
          const gr::ArchivedRecording& which, std::vector<uint8_t>& out, std::string& why) {
  const auto high = [&](size_t i) { return static_cast<uint32_t>(which.own[i] >> 32); };
  const auto low = [&](size_t i) { return static_cast<uint32_t>(which.own[i]); };
  ArchiveEntry e;
  e.name = which.name;
  e.packed = low(0);
  e.size = high(1);
  e.kind = low(1);
  e.middle = high(2);
  e.check = low(2);
  const uint64_t at = high(0);
  if (at > size || e.packed > size - at) return why = "it lies outside the archive", false;
  std::vector<uint8_t> stored(e.packed);
  if (!from(at, stored)) return why = kCut, false;
  return of.entry(stored, e, out, why);  // `data` 0: these bytes are the entry's alone
}

}  // namespace

gr::ArchiveKind archive_kind(const DemoArchive& archive) {
  return {
      .ending = std::string(".") + archive.ending,
      .list = [&archive](const ge::vfs::BytesAt& from, uint64_t size,
                         std::vector<gr::ArchivedRecording>& out,
                         std::string& why) { return list(archive, from, size, out, why); },
      .take = [&archive](const ge::vfs::BytesAt& from, uint64_t size,
                         const gr::ArchivedRecording& which, std::vector<uint8_t>& out,
                         std::string& why) { return take(archive, from, size, which, out, why); }};
}

gr::SiteReading site_reading(const std::string& game, std::vector<std::string> endings) {
  gr::SiteReading out;
  out.endings = std::move(endings);
  out.plays = game;
  out.by_name = [](const std::string& name, gr::RecordingFacts& facts) {
    ge::classic::facts_from_name(name, facts);
  };
  for (const ClientModule* m : client_modules()) {
    if (m->archive != nullptr) out.archives.push_back(archive_kind(*m->archive));
  }
  return out;
}

std::vector<gr::KnownSite> known_sites(const std::string& game) {
  gr::Part2 p;
  for (const ClientModule* m : client_modules())
    if (m->demo_sites != nullptr && m->id == game) m->demo_sites(p);
  return p.known;
}

}  // namespace shooters_edge::client
