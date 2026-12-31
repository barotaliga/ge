// ge:summary Closes a demo, writes the metadata block after its ending, reads one without it
// ge:keywords demo-metadata embed embed_bare close_own_bytes demo_own_bytes metadata-block
// ge:skill replay shooter
// ge:test tests/shooters_edge_demo_embed_test.cpp
#include "shooters_edge/client/demos/demo_embed.hpp"

#include <optional>
#include <utility>

#include "replay/metadata_block.hpp"
#include "shooters_edge/client/demos/demo_archive.hpp"
#include "vfs/unpack.hpp"

namespace shooters_edge::client {

namespace md = ge::replay::metadata;

uint32_t demo_u32(std::span<const uint8_t> b, size_t at) {
  uint32_t v = 0;
  for (size_t i = 0; i < 4; i++) v |= uint32_t{b[at + i]} << (8 * i);
  return v;
}

void put_demo_u32(std::vector<uint8_t>& out, uint32_t v) {
  for (int i = 0; i < 4; i++) out.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

std::span<const uint8_t> demo_own_bytes(std::span<const uint8_t> file) {
  const std::optional<md::BlockPlace> p = md::find_block(file, static_cast<int64_t>(file.size()));
  if (!p) return file;
  const auto at = static_cast<size_t>(p->at);
  if (p->bare) return file.first(at);
  // The only record that is known to hold one: a received message to the file's last byte.
  const bool record =
      at >= kBlockRecordHead && file[at - 5] == 1 && demo_u32(file, at - 4) == file.size() - at;
  return record ? file.first(at - kBlockRecordHead) : file;
}

bool close_own_bytes(const std::vector<uint8_t>& file, CloseDemo close, std::vector<uint8_t>& own,
                     std::string& error) {
  if (ge::vfs::wrapping_of(file) != ge::vfs::Wrapping::none || demo_packing_of(file) != nullptr) {
    error = "it is packed: unpack it first, the description goes inside the demo itself";
    return false;
  }
  if (const auto p = md::find_block(file, static_cast<int64_t>(file.size()));
      p && p->version != md::kBlockVersion) {
    error = "its metadata block is of version " + std::to_string(p->version) +
            ", which this program does not know, so it is left as it is";
    return false;
  }
  const std::span<const uint8_t> bytes = demo_own_bytes(file);
  own.assign(bytes.begin(), bytes.end());
  return close(own, error);
}

bool embed_bare(std::vector<uint8_t>& file, const md::Demo& demo, CloseDemo close,
                std::string& error) {
  std::vector<uint8_t> own;
  if (!close_own_bytes(file, close, own, error)) return false;
  // A block that was there stays under the new one until the engine has said it may go.
  const size_t had = demo_own_bytes(file).size();
  own.insert(own.end(), file.begin() + static_cast<std::ptrdiff_t>(had), file.end());
  if (!md::write_block(own, demo, error)) return false;
  file = std::move(own);
  return true;
}

}  // namespace shooters_edge::client
