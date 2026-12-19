// ge:summary Quake III Arena's packs told to clients: ids, the pure proof, a pack sent in blocks
// ge:keywords q3 packs pure pack-id proof claim judge sending blocks window budget stock
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_packs_test.cpp
#include "shooters_edge/q3/net/q3_packs.hpp"

#include <algorithm>
#include <cctype>

#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/q3/server/q3_server_message.hpp"
#include "shooters_edge/server/md4.hpp"

namespace shooters_edge::net {
namespace {

// The digest's word of `lead` (when asked) and then every sum, each as four bytes low first.
uint32_t fold_sums(std::span<const uint32_t> sums, const int32_t* lead) {
  std::vector<uint8_t> bytes;
  bytes.reserve((sums.size() + 1) * 4);
  const auto put = [&](uint32_t v) {
    for (int shift = 0; shift < 32; shift += 8) bytes.push_back(uint8_t(v >> shift));
  };
  if (lead != nullptr) put(uint32_t(*lead));
  for (const uint32_t sum : sums) put(sum);
  return server::md4_word(bytes);
}

std::string number(uint32_t v) { return std::to_string(int32_t(v)); }

void pair(std::string& info, std::string_view key, const std::string& value) {
  info += '\\';
  info += key;
  info += '\\';
  info += value;
}

void spaced(std::string& line, const std::string& word) {
  if (!line.empty()) line += ' ';
  line += word;
}

std::string_view file_of(std::string_view name) {
  const size_t slash = name.rfind('/');
  return slash == name.npos ? name : name.substr(slash + 1);
}

}  // namespace

uint32_t q3_pack_id(std::span<const uint32_t> sums) { return fold_sums(sums, nullptr); }

uint32_t q3_pack_proof(std::span<const uint32_t> sums, int32_t feed) {
  return fold_sums(sums, &feed);
}

bool q3_stock_pack(std::string_view name) {
  const size_t slash = name.find('/');
  if (slash == name.npos) return false;
  std::string folder(name.substr(0, slash)), file(name.substr(slash + 1));
  for (char& c : folder) c = char(std::tolower(uint8_t(c)));
  for (char& c : file) c = char(std::tolower(uint8_t(c)));
  const bool base = folder == "baseq3", pack = folder == "missionpack";
  if (!base && !pack) return false;
  if (file.size() != 4 || file.compare(0, 3, "pak") != 0) return false;
  return file[3] >= '0' && file[3] <= (base ? '8' : '3');
}

namespace {

// "baseq3/pak0" of a zip mounted from ".../baseq3/pak0.pk3".
std::string pack_name(const ge::vfs::Source& source) {
  std::string_view file = source.path;
  if (const size_t slash = file.find_last_of("/\\"); slash != file.npos)
    file.remove_prefix(slash + 1);
  if (const size_t dot = file.rfind('.'); dot != file.npos) file = file.substr(0, dot);
  return source.game + "/" + std::string(file);
}

}  // namespace

std::vector<Q3Pack> q3_packs_mounted(const ge::vfs::SearchPath& files) {
  std::vector<Q3Pack> packs;
  for (size_t n = files.sources.size(); n-- > 0;) {
    const ge::vfs::Source& source = files.sources[n];
    if (source.kind != ge::vfs::SourceKind::zip) continue;
    Q3Pack pack;
    pack.name = pack_name(source);
    for (const ge::vfs::ZipEntry& entry : source.zip.entries)
      if (entry.size != 0) pack.sums.push_back(entry.crc);
    pack.id = q3_pack_id(pack.sums);
    pack.client_game = ge::vfs::zip_find(source.zip, "vm/cgame.qvm") != nullptr;
    pack.menus = ge::vfs::zip_find(source.zip, "vm/ui.qvm") != nullptr;
    pack.stock = q3_stock_pack(pack.name);
    packs.push_back(std::move(pack));
  }
  return packs;
}

void q3_packs_want(std::vector<Q3Pack>& packs, const ge::vfs::SearchPath& files,
                   std::string_view map) {
  std::string from;
  if (const ge::vfs::FileRef* at = ge::vfs::find(files, "maps/" + std::string(map) + ".bsp"))
    if (files.sources[at->source].kind == ge::vfs::SourceKind::zip)
      from = pack_name(files.sources[at->source]);
  bool game = false, menus = false;
  for (Q3Pack& p : packs) {
    p.wanted = !p.stock || p.name == from || (p.client_game && !game) || (p.menus && !menus);
    game = game || p.client_game;
    menus = menus || p.menus;
  }
}

bool q3_pack_read_counts(std::string_view name) {
  std::string low(name);
  for (char& c : low) c = char(std::tolower(uint8_t(c)));
  // Read out of every pack by every server and client alike, so no pack is needed for them.
  for (const std::string_view end :
       {".shader", ".txt", ".cfg", ".config", ".bot", ".arena", ".menu"})
    if (low.ends_with(end)) return false;
  return low.find("levelshots") == std::string::npos;
}

void q3_packs_want_read(std::vector<Q3Pack>& packs, const ge::vfs::SearchPath& files,
                        std::string_view map, std::span<const std::string> read,
                        std::string_view base) {
  const auto pack_of = [&files](std::string_view name) -> std::string {
    const ge::vfs::FileRef* at = ge::vfs::find(files, name);
    if (at == nullptr || files.sources[at->source].kind != ge::vfs::SourceKind::zip) return {};
    return pack_name(files.sources[at->source]);
  };
  std::vector<std::string> used{pack_of("maps/" + std::string(map) + ".bsp"),
                                pack_of("vm/qagame.qvm"), pack_of("vm/cgame.qvm"),
                                pack_of("vm/ui.qvm")};
  for (const std::string& name : read)
    if (q3_pack_read_counts(name)) used.push_back(pack_of(name));
  for (Q3Pack& p : packs) {
    const std::string_view folder = std::string_view(p.name).substr(0, p.name.find('/'));
    p.wanted = !ge::vfs::same_name(folder, base) ||
               std::find(used.begin(), used.end(), p.name) != used.end();
  }
}

std::string q3_map_pack_alias(std::string_view folder, std::string_view map) {
  std::string out = std::string(folder) + "/maps-" + std::string(map);
  for (char& c : out) c = char(std::tolower(uint8_t(c)));
  return out;
}

std::string_view q3_map_pack_of_alias(std::string_view name) {
  std::string_view file = file_of(name);
  if (file.size() > 4 && ge::vfs::same_name(file.substr(file.size() - 4), ".pk3"))
    file.remove_suffix(4);
  if (file.size() <= 5 || !ge::vfs::same_name(file.substr(0, 5), "maps-")) return {};
  return file.substr(5);
}

bool q3_pack_of_zip(std::string name, std::span<const uint8_t> bytes, Q3Pack& out) {
  ge::vfs::Zip zip;
  std::string why;
  if (bytes.empty() || !ge::vfs::read_zip(bytes, &zip, &why)) return false;
  out = Q3Pack{};
  out.name = std::move(name);
  for (const ge::vfs::ZipEntry& entry : zip.entries)
    if (entry.size != 0) out.sums.push_back(entry.crc);
  out.id = q3_pack_id(out.sums);
  out.client_game = ge::vfs::zip_find(zip, "vm/cgame.qvm") != nullptr;
  out.menus = ge::vfs::zip_find(zip, "vm/ui.qvm") != nullptr;
  return true;
}

bool q3_packs_checkable(std::span<const Q3Pack> packs) {
  bool game = false, menus = false;
  for (const Q3Pack& p : packs) game = game || p.client_game, menus = menus || p.menus;
  return game && menus;
}

std::span<const uint8_t> q3_pack_file(const ge::vfs::SearchPath& files, std::string_view name) {
  for (const ge::vfs::Source& source : files.sources)
    if (source.kind == ge::vfs::SourceKind::zip &&
        ge::vfs::same_name(pack_name(source) + ".pk3", name))
      return source.bytes;
  return {};
}

void q3_packs_tell(const Q3PackList& list, std::string& info) {
  std::string ids, names, wanted_ids, wanted_names;
  for (const Q3Pack& p : list.packs) {
    if (list.pure) {
      spaced(ids, number(p.id));
      spaced(names, std::string(file_of(p.name)));
    }
    if (p.wanted) {
      spaced(wanted_ids, number(p.id));
      spaced(wanted_names, p.name);
    }
  }
  pair(info, "sv_pure", list.pure ? "1" : "0");
  pair(info, "sv_paks", ids);
  pair(info, "sv_pakNames", names);
  pair(info, "sv_referencedPaks", wanted_ids);
  pair(info, "sv_referencedPakNames", wanted_names);
  if (!list.map_pack.empty()) pair(info, "sv_mapPack", list.map_pack);
  if (!list.map_repo.empty()) pair(info, "sv_mapRepo", list.map_repo);
}

std::vector<std::string> q3_packs_missing(std::string_view system_info,
                                          std::span<const Q3Pack> mine) {
  std::vector<std::string> ids, names, missing;
  ge::gen3::line_words(ge::gen3::packet_info_value(system_info, "sv_referencedPaks"), ids);
  ge::gen3::line_words(ge::gen3::packet_info_value(system_info, "sv_referencedPakNames"), names);
  for (size_t i = 0; i < ids.size() && i < names.size(); i++) {
    if (q3_stock_pack(names[i])) continue;
    const uint32_t id = uint32_t(ge::gen3::read_int(ids[i]));
    const bool held =
        std::any_of(mine.begin(), mine.end(), [&](const Q3Pack& p) { return p.id == id; });
    if (!held) missing.push_back(names[i] + ".pk3");
  }
  return missing;
}

std::string q3_pure_claim(const Q3PackList& list, int32_t feed, int32_t level_id) {
  std::string programs[2], read;
  uint32_t fold = uint32_t(feed), count = 0;
  for (const Q3Pack& p : list.packs) {
    const std::string proof = number(q3_pack_proof(p.sums, feed));
    if (p.client_game && programs[0].empty()) programs[0] = proof;
    if (p.menus && programs[1].empty()) programs[1] = proof;
    if (!p.wanted) continue;
    spaced(read, proof);
    fold ^= q3_pack_proof(p.sums, feed);
    count++;
  }
  std::string claim = "cp " + std::to_string(level_id);
  for (const std::string& program : programs)
    if (!program.empty()) claim += " " + program;
  claim += " @";
  if (!read.empty()) claim += " " + read;
  return claim + " " + number(fold ^ count);
}

Q3Purity q3_pure_judge(const Q3PackList& list, int32_t feed, int32_t level_id,
                       std::span<const std::string> words) {
  if (words.size() >= 2 && ge::gen3::read_int(words[1]) < level_id) return Q3Purity::stale;
  // cp, the level, two programs, the mark, and at least the fold.
  if (words.size() < 6 || words[4] != "@") return Q3Purity::unpure;

  // The two programs must come out of the packs ours would.
  std::vector<uint32_t> ours;
  uint32_t programs[2] = {0, 0};
  bool have[2] = {false, false};
  for (const Q3Pack& p : list.packs) {
    const uint32_t proof = q3_pack_proof(p.sums, feed);
    ours.push_back(proof);
    if (p.client_game && !have[0]) programs[0] = proof, have[0] = true;
    if (p.menus && !have[1]) programs[1] = proof, have[1] = true;
  }
  for (size_t i = 0; i < 2; i++)
    if (!have[i] || words[2 + i] == "@" ||
        uint32_t(ge::gen3::read_int(words[2 + i])) != programs[i])
      return Q3Purity::unpure;

  // Each pack it read is one of ours and named once; the last number folds them with the feed.
  std::vector<uint32_t> theirs;
  for (size_t i = 5; i + 1 < words.size(); i++)
    theirs.push_back(uint32_t(ge::gen3::read_int(words[i])));
  uint32_t fold = uint32_t(feed) ^ uint32_t(theirs.size());
  for (size_t i = 0; i < theirs.size(); i++) {
    if (std::find(ours.begin(), ours.end(), theirs[i]) == ours.end()) return Q3Purity::unpure;
    if (std::find(theirs.begin(), theirs.begin() + ptrdiff_t(i), theirs[i]) !=
        theirs.begin() + ptrdiff_t(i))
      return Q3Purity::unpure;
    fold ^= theirs[i];
  }
  return fold == uint32_t(ge::gen3::read_int(words.back())) ? Q3Purity::pure : Q3Purity::unpure;
}

int32_t q3_send_blocks(size_t bytes) {
  return int32_t((bytes + kQ3SendBlock - 1) / kQ3SendBlock) + 1;
}

int q3_send_budget(int32_t rate, int32_t snapshot_ms) {
  if (rate <= 0) return 1;
  const int64_t bytes = int64_t(rate) * snapshot_ms / 1000;
  return int(std::clamp<int64_t>(bytes / int64_t(kQ3SendBlock) + 1, 1, 4));
}

void q3_send_write(ge::gen3::BitWriter& w, Q3Sending& s, int most, int32_t now_ms) {
  if (s.name.empty()) return;
  if (!s.refusal.empty()) {
    // Block 0 with a size no file has, and the words.
    w.write_byte(ge::gen3::kSvcDownload);
    w.write_short(0);
    w.write_long(-1);
    w.write_string(s.refusal);
    s = Q3Sending{};
    return;
  }
  const int32_t blocks = q3_send_blocks(s.file.size());
  const int32_t edge = std::min(blocks, s.confirmed + kQ3SendAhead);
  for (; most > 0; most--) {
    if (s.confirmed >= blocks) return;
    if (s.next >= edge) {
      if (now_ms - s.wrote_ms <= kQ3SendAgainMs) return;
      s.blocks_again += uint64_t(s.next - s.confirmed);
      s.next = s.confirmed;
    }
    const size_t at = std::min(size_t(s.next) * kQ3SendBlock, s.file.size());
    const size_t size = std::min(kQ3SendBlock, s.file.size() - at);
    w.write_byte(ge::gen3::kSvcDownload);
    w.write_short(s.next);
    if (s.next == 0) w.write_long(int32_t(s.file.size()));
    w.write_short(int(size));
    if (size != 0) w.write_data(s.file.subspan(at, size));
    s.next++;
    s.blocks_out++;
    s.wrote_ms = now_ms;
  }
}

Q3SendAck q3_send_ack(Q3Sending& s, int32_t block, int32_t now_ms) {
  if (s.name.empty() || block != s.confirmed) return Q3SendAck::broken;
  s.confirmed++;
  s.wrote_ms = now_ms;
  if (s.confirmed < q3_send_blocks(s.file.size())) return Q3SendAck::more;
  s = Q3Sending{};
  return Q3SendAck::done;
}

}  // namespace shooters_edge::net
