// Quake's Dzip archive as its client row's hook (client/demos/demo_archive.hpp): the archive's own
// entries carried as the shared entry (a directory's kind 7 is a folder; the kind, the size before
// zlib and the checksum handed back unchanged).
//
// ge:summary Quake's Dzip archive offered through the client row's archive hook
// ge:keywords dzip dz demo-archive archive-entry q1_dzip_archive module-hook
// ge:skill shooter
// ge:test tests/shooters_edge_q1_demo_dzip_test.cpp
#include "shooters_edge/games/q1/client/q1_demo_dzip.hpp"

namespace shooters_edge::client {

namespace {

constexpr uint32_t kFolder = 7;

ArchiveEntry shared(const DzipEntry& e) {
  ArchiveEntry a;
  a.name = e.name;
  a.file = e.type != kFolder;
  a.data = e.data;
  a.packed = e.packed;
  a.size = e.size;
  a.kind = e.type;
  a.middle = e.middle;
  a.check = e.check;
  return a;
}

bool unpack(std::span<const uint8_t> bytes, std::vector<uint8_t>& out, std::string& name,
            std::string& error, const std::function<bool(std::string_view)>& pick) {
  return dzip_unpack(bytes, out, name, error, pick);
}

bool directory(std::span<const uint8_t> dir, uint32_t count, uint64_t archive_bytes,
               std::vector<ArchiveEntry>& out, std::string& error) {
  std::vector<DzipEntry> entries;
  if (!dzip_directory(dir, count, archive_bytes, entries, error)) return false;
  out.clear();
  for (const DzipEntry& e : entries) out.push_back(shared(e));
  return true;
}

bool entry(std::span<const uint8_t> stored, const ArchiveEntry& a, std::vector<uint8_t>& out,
           std::string& error) {
  DzipEntry e;
  e.name = a.name;
  e.type = a.kind;
  e.data = 0;
  e.packed = a.packed;
  e.size = a.size;
  e.middle = a.middle;
  e.check = a.check;
  return dzip_entry(stored, e, out, error);
}

}  // namespace

const DemoArchive q1_dzip_archive{.word = "dzip",
                                  .ending = "dz",
                                  .is = &is_dzip,
                                  .unpack = &unpack,
                                  .head_bytes = 12,
                                  .head = &dzip_head,
                                  .directory = &directory,
                                  .entry = &entry};

}  // namespace shooters_edge::client
