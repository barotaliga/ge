// Packs told to clients (packs.hpp).
//
// ge:summary Packs told to clients: ids, the pure proof, map pack aliases, a pack sent in blocks
// ge:keywords packs pure pack-id proof claim judge sending blocks window budget stock
// ge:skill gen3 net
// ge:test tests/gen3_packs_test.cpp
#include "gen3/packs.hpp"

#include <algorithm>
#include <cctype>

#include "bsp/md4.hpp"
#include "gen3/oob.hpp"
#include "gen3/server_message.hpp"
#include "gen3/text.hpp"

namespace ge::gen3 {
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
  return ge::bsp::md4_word(bytes);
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

uint32_t pack_id(std::span<const uint32_t> sums) { return fold_sums(sums, nullptr); }

uint32_t pack_proof(std::span<const uint32_t> sums, int32_t feed) { return fold_sums(sums, &feed); }

namespace {

// "<folder>/pak0" of a zip mounted from ".../<folder>/pak0.pk3".
std::string pack_name(const ge::vfs::Source& source) {
  std::string_view file = source.path;
  if (const size_t slash = file.find_last_of("/\\"); slash != file.npos)
    file.remove_prefix(slash + 1);
  if (const size_t dot = file.rfind('.'); dot != file.npos) file = file.substr(0, dot);
  return source.game + "/" + std::string(file);
}

// The checksums a pack's id is made of: its files that have bytes, in the directory's order.
std::vector<uint32_t> sums_of(const ge::vfs::Zip& zip) {
  std::vector<uint32_t> sums;
  for (const ge::vfs::ZipEntry& entry : zip.entries)
    if (entry.size != 0) sums.push_back(entry.crc);
  return sums;
}

// The ids of the packs a server that checks them names, in its order; none when it checks none.
std::vector<uint32_t> ids_checked(std::string_view system_info) {
  std::vector<uint32_t> ids;
  if (packet_info_value(system_info, "sv_pure") != "1") return ids;
  std::vector<std::string> words;
  line_words(packet_info_value(system_info, "sv_paks"), words);
  for (const std::string& word : words) ids.push_back(uint32_t(read_int(word)));
  return ids;
}

}  // namespace

std::vector<Pack> packs_mounted(const PackGame& game, const ge::vfs::SearchPath& files) {
  std::vector<Pack> packs;
  for (size_t n = files.sources.size(); n-- > 0;) {
    const ge::vfs::Source& source = files.sources[n];
    if (source.kind != ge::vfs::SourceKind::zip) continue;
    Pack pack;
    pack.name = pack_name(source);
    pack.sums = sums_of(source.zip);
    pack.id = pack_id(pack.sums);
    pack.client_game = ge::vfs::zip_find(source.zip, game.client_program) != nullptr;
    pack.menus = ge::vfs::zip_find(source.zip, game.menus_program) != nullptr;
    pack.stock = game.stock(pack.name);
    packs.push_back(std::move(pack));
  }
  return packs;
}

void packs_want(std::vector<Pack>& packs, const ge::vfs::SearchPath& files, std::string_view map) {
  std::string from;
  if (const ge::vfs::FileRef* at = ge::vfs::find(files, "maps/" + std::string(map) + ".bsp"))
    if (files.sources[at->source].kind == ge::vfs::SourceKind::zip)
      from = pack_name(files.sources[at->source]);
  bool game = false, menus = false;
  for (Pack& p : packs) {
    p.wanted = !p.stock || p.name == from || (p.client_game && !game) || (p.menus && !menus);
    game = game || p.client_game;
    menus = menus || p.menus;
  }
}

void packs_want_read(const PackGame& game, std::vector<Pack>& packs,
                     const ge::vfs::SearchPath& files, std::string_view map,
                     std::span<const std::string> read, std::string_view base) {
  const auto pack_of = [&files](std::string_view name) -> std::string {
    const ge::vfs::FileRef* at = ge::vfs::find(files, name);
    if (at == nullptr || files.sources[at->source].kind != ge::vfs::SourceKind::zip) return {};
    return pack_name(files.sources[at->source]);
  };
  std::vector<std::string> used{pack_of("maps/" + std::string(map) + ".bsp"),
                                pack_of(game.server_program), pack_of(game.client_program),
                                pack_of(game.menus_program)};
  for (const std::string& name : read)
    if (game.read_counts(name)) used.push_back(pack_of(name));
  for (Pack& p : packs) {
    const std::string_view folder = std::string_view(p.name).substr(0, p.name.find('/'));
    p.wanted = !ge::vfs::same_name(folder, base) ||
               std::find(used.begin(), used.end(), p.name) != used.end();
  }
}

std::string map_pack_alias(std::string_view folder, std::string_view map) {
  std::string out = std::string(folder) + "/maps-" + std::string(map);
  for (char& c : out) c = char(std::tolower(uint8_t(c)));
  return out;
}

std::string_view map_pack_of_alias(std::string_view name) {
  std::string_view file = file_of(name);
  if (file.size() > 4 && ge::vfs::same_name(file.substr(file.size() - 4), kPackEnding))
    file.remove_suffix(4);
  if (file.size() <= 5 || !ge::vfs::same_name(file.substr(0, 5), "maps-")) return {};
  return file.substr(5);
}

bool pack_of_zip(const PackGame& game, std::string name, std::span<const uint8_t> bytes,
                 Pack& out) {
  ge::vfs::Zip zip;
  std::string why;
  if (bytes.empty() || !ge::vfs::read_zip(bytes, &zip, &why)) return false;
  out = Pack{};
  out.name = std::move(name);
  out.sums = sums_of(zip);
  out.id = pack_id(out.sums);
  out.client_game = ge::vfs::zip_find(zip, game.client_program) != nullptr;
  out.menus = ge::vfs::zip_find(zip, game.menus_program) != nullptr;
  return true;
}

bool packs_checkable(std::span<const Pack> packs) {
  bool game = false, menus = false;
  for (const Pack& p : packs) game = game || p.client_game, menus = menus || p.menus;
  return game && menus;
}

std::span<const uint8_t> pack_file(const ge::vfs::SearchPath& files, std::string_view name) {
  for (const ge::vfs::Source& source : files.sources)
    if (source.kind == ge::vfs::SourceKind::zip &&
        ge::vfs::same_name(pack_name(source) + std::string(kPackEnding), name))
      return source.bytes;
  return {};
}

void packs_tell(const PackList& list, std::string& info) {
  std::string ids, names, wanted_ids, wanted_names;
  for (const Pack& p : list.packs) {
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

std::vector<NamedPack> packs_referenced(std::string_view system_info) {
  std::vector<std::string> ids, names;
  line_words(packet_info_value(system_info, "sv_referencedPaks"), ids);
  line_words(packet_info_value(system_info, "sv_referencedPakNames"), names);
  std::vector<NamedPack> out;
  for (size_t i = 0; i < ids.size() && i < names.size(); i++)
    out.push_back({uint32_t(read_int(ids[i])), names[i]});
  return out;
}

std::vector<std::string> packs_missing(const PackGame& game, std::string_view system_info,
                                       std::span<const Pack> mine) {
  std::vector<std::string> missing;
  for (const NamedPack& told : packs_unheld(system_info, mine))
    if (!game.stock(told.name)) missing.push_back(told.name + std::string(kPackEnding));
  return missing;
}

std::vector<NamedPack> packs_unheld(std::string_view system_info, std::span<const Pack> mine) {
  std::vector<NamedPack> told = packs_referenced(system_info);
  std::erase_if(told, [&](const NamedPack& t) {
    return std::any_of(mine.begin(), mine.end(), [&](const Pack& p) { return p.id == t.id; });
  });
  return told;
}

PackList packs_listed(const PackList& mine, std::string_view system_info) {
  const std::vector<uint32_t> named = ids_checked(system_info);
  if (named.empty()) return mine;
  PackList list = mine;
  list.packs.clear();
  bool game = false, menus = false;
  for (const uint32_t id : named) {
    const auto held = std::find_if(mine.packs.begin(), mine.packs.end(),
                                   [id](const Pack& p) { return p.id == id; });
    const bool taken = std::any_of(list.packs.begin(), list.packs.end(),
                                   [id](const Pack& p) { return p.id == id; });
    if (held == mine.packs.end() || taken) continue;
    Pack pack = *held;
    pack.wanted = !pack.stock || (pack.client_game && !game) || (pack.menus && !menus);
    game = game || pack.client_game;
    menus = menus || pack.menus;
    list.packs.push_back(std::move(pack));
  }
  return list;
}

std::vector<bool> packs_unlisted(const ge::vfs::SearchPath& files, std::string_view system_info) {
  const std::vector<uint32_t> named = ids_checked(system_info);
  std::vector<bool> out;
  if (named.empty()) return out;
  out.reserve(files.sources.size());
  for (const ge::vfs::Source& source : files.sources)
    out.push_back(source.kind == ge::vfs::SourceKind::zip &&
                  std::find(named.begin(), named.end(), pack_id(sums_of(source.zip))) ==
                      named.end());
  return out;
}

std::string pure_claim(const PackList& list, int32_t feed, int32_t level_id) {
  std::string programs[2], read;
  uint32_t fold = uint32_t(feed), count = 0;
  for (const Pack& p : list.packs) {
    const std::string proof = number(pack_proof(p.sums, feed));
    if (p.client_game && programs[0].empty()) programs[0] = proof;
    if (p.menus && programs[1].empty()) programs[1] = proof;
    if (!p.wanted) continue;
    spaced(read, proof);
    fold ^= pack_proof(p.sums, feed);
    count++;
  }
  std::string claim = "cp " + std::to_string(level_id);
  for (const std::string& program : programs)
    if (!program.empty()) claim += " " + program;
  claim += " @";
  if (!read.empty()) claim += " " + read;
  return claim + " " + number(fold ^ count);
}

Purity pure_judge(const PackList& list, int32_t feed, int32_t level_id,
                  std::span<const std::string> words) {
  if (words.size() >= 2 && read_int(words[1]) < level_id) return Purity::stale;
  // cp, the level, two programs, the mark, and at least the fold.
  if (words.size() < 6 || words[4] != "@") return Purity::unpure;

  // The two programs must come out of the packs ours would.
  std::vector<uint32_t> ours;
  uint32_t programs[2] = {0, 0};
  bool have[2] = {false, false};
  for (const Pack& p : list.packs) {
    const uint32_t proof = pack_proof(p.sums, feed);
    ours.push_back(proof);
    if (p.client_game && !have[0]) programs[0] = proof, have[0] = true;
    if (p.menus && !have[1]) programs[1] = proof, have[1] = true;
  }
  for (size_t i = 0; i < 2; i++)
    if (!have[i] || words[2 + i] == "@" || uint32_t(read_int(words[2 + i])) != programs[i])
      return Purity::unpure;

  // Each pack it read is one of ours and named once; the last number folds them with the feed.
  std::vector<uint32_t> theirs;
  for (size_t i = 5; i + 1 < words.size(); i++) theirs.push_back(uint32_t(read_int(words[i])));
  uint32_t fold = uint32_t(feed) ^ uint32_t(theirs.size());
  for (size_t i = 0; i < theirs.size(); i++) {
    if (std::find(ours.begin(), ours.end(), theirs[i]) == ours.end()) return Purity::unpure;
    if (std::find(theirs.begin(), theirs.begin() + ptrdiff_t(i), theirs[i]) !=
        theirs.begin() + ptrdiff_t(i))
      return Purity::unpure;
    fold ^= theirs[i];
  }
  return fold == uint32_t(read_int(words.back())) ? Purity::pure : Purity::unpure;
}

int32_t send_blocks(size_t bytes) { return int32_t((bytes + kSendBlock - 1) / kSendBlock) + 1; }

int send_budget(int32_t rate, int32_t snapshot_ms) {
  if (rate <= 0) return 1;
  const int64_t bytes = int64_t(rate) * snapshot_ms / 1000;
  return int(std::clamp<int64_t>(bytes / int64_t(kSendBlock) + 1, 1, 4));
}

void send_write(BitWriter& w, Sending& s, int most, int32_t now_ms) {
  if (s.name.empty()) return;
  if (!s.refusal.empty()) {
    // Block 0 with a size no file has, and the words.
    w.write_byte(kSvcDownload);
    w.write_short(0);
    w.write_long(-1);
    w.write_string(s.refusal);
    s = Sending{};
    return;
  }
  const int32_t blocks = send_blocks(s.file.size());
  const int32_t edge = std::min(blocks, s.confirmed + kSendAhead);
  for (; most > 0; most--) {
    if (s.confirmed >= blocks) return;
    if (s.next >= edge) {
      if (now_ms - s.wrote_ms <= kSendAgainMs) return;
      s.blocks_again += uint64_t(s.next - s.confirmed);
      s.next = s.confirmed;
    }
    const size_t at = std::min(size_t(s.next) * kSendBlock, s.file.size());
    const size_t size = std::min(kSendBlock, s.file.size() - at);
    w.write_byte(kSvcDownload);
    w.write_short(s.next);
    if (s.next == 0) w.write_long(int32_t(s.file.size()));
    w.write_short(int(size));
    if (size != 0) w.write_data(s.file.subspan(at, size));
    s.next++;
    s.blocks_out++;
    s.wrote_ms = now_ms;
  }
}

SendAck send_ack(Sending& s, int32_t block, int32_t now_ms) {
  if (s.name.empty() || block != s.confirmed) return SendAck::broken;
  s.confirmed++;
  s.wrote_ms = now_ms;
  if (s.confirmed < send_blocks(s.file.size())) return SendAck::more;
  s = Sending{};
  return SendAck::done;
}

}  // namespace ge::gen3
