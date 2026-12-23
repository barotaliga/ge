// The kit's packs told to clients (gen3/packs.hpp) over a game's part (here a toy one whose own
// packs are pak0 to pak2 of its base folder): a pack's id and proof, the system info's pairs and
// the packs a client lacks, a client's claim judged, a file sent in blocks with its window, a map
// pack's alias and a pack read from a zip.
//
// ge:summary Test: pack ids and proofs, the system info, claims judged, blocks sent, map packs
// ge:keywords test packs pure proof claim judge download blocks window map-pack alias packgame
// ge:skill gen3 net testing
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "gen3/oob.hpp"
#include "gen3/packs.hpp"
#include "gen3/server_message.hpp"
#include "vfs/zip.hpp"

namespace gn = ge::gen3;

namespace {

bool toy_stock(std::string_view name) {
  return name == "baseq3/pak0" || name == "baseq3/pak1" || name == "baseq3/pak2";
}
bool toy_counts(std::string_view name) { return !name.ends_with(".txt"); }
constexpr gn::PackGame kGame{"vm/server.qvm", "vm/cgame.qvm", "vm/ui.qvm", &toy_stock, &toy_counts};

std::vector<uint8_t> text(std::string_view s) { return {s.begin(), s.end()}; }

gn::PackList three_packs() {
  gn::PackList list;
  list.packs = {{"baseq3/arena", {0x11, 0x22}, 0, false, false, true, false},
                {"baseq3/pak1", {0x33}, 0, false, false, false, true},
                {"baseq3/pak0", {0x44, 0x55, 0x66}, 0, true, true, true, true}};
  for (gn::Pack& p : list.packs) p.id = gn::pack_id(p.sums);
  list.pure = true;
  return list;
}

std::vector<std::string> words_of(const std::string& line) {
  std::vector<std::string> words;
  gn::line_words(line, words);
  return words;
}

}  // namespace

TEST(a_packs_id_is_its_files_and_its_proof_is_the_levels) {
  const std::vector<uint32_t> sums = {0xDEADBEEF, 0x01020304}, other = {0xDEADBEEF, 0x01020305};
  CHECK(gn::pack_id(sums) == gn::pack_id(sums));
  CHECK(gn::pack_id(sums) != gn::pack_id(other));
  CHECK(gn::pack_proof(sums, 7) != gn::pack_proof(sums, 8));
  CHECK(gn::pack_proof(sums, 7) != gn::pack_id(sums));
}

TEST(the_system_info_names_every_pack_when_pure_and_the_wanted_ones_always) {
  gn::PackList list = three_packs();
  std::string info;
  gn::packs_tell(list, info);
  CHECK(gn::packet_info_value(info, "sv_pure") == "1");
  CHECK(gn::packet_info_value(info, "sv_pakNames") == "arena pak1 pak0");
  CHECK(words_of(gn::packet_info_value(info, "sv_paks")).size() == 3);
  CHECK(gn::packet_info_value(info, "sv_referencedPakNames") == "baseq3/arena baseq3/pak0");
  list.pure = false;
  info.clear();
  gn::packs_tell(list, info);
  CHECK(gn::packet_info_value(info, "sv_pure") == "0" &&
        gn::packet_info_value(info, "sv_paks").empty());
  CHECK(words_of(gn::packet_info_value(info, "sv_referencedPaks")).size() == 2);

  // A client with the game's own packs lacks the one that is not.
  const std::vector<gn::Pack> mine = {list.packs[1], list.packs[2]};
  const std::vector<std::string> missing = gn::packs_missing(kGame, info, mine);
  CHECK(missing.size() == 1 && missing[0] == "baseq3/arena.pk3");
  CHECK(gn::packs_missing(kGame, info, list.packs).empty());
}

TEST(a_claim_from_the_same_packs_is_pure_and_any_other_is_not) {
  const gn::PackList list = three_packs();
  const int32_t feed = 0x1234567, level = 40;
  const std::vector<std::string> claim = words_of(gn::pure_claim(list, feed, level));
  CHECK(claim.size() == 8 && claim[0] == "cp" && claim[1] == "40" && claim[4] == "@");
  CHECK(gn::pure_judge(list, feed, level, claim) == gn::Purity::pure);
  // Written for the level before.
  CHECK(gn::pure_judge(list, feed, level + 1, claim) == gn::Purity::stale);
  // Folded with another feed.
  CHECK(gn::pure_judge(list, feed + 1, level, claim) == gn::Purity::unpure);
  // A pack of the client's own in place of one of ours.
  gn::PackList other = list;
  other.packs[0].sums.push_back(0x77);
  CHECK(gn::pure_judge(list, feed, level, words_of(gn::pure_claim(other, feed, level))) ==
        gn::Purity::unpure);
  // Another game program.
  other = list;
  other.packs[2].sums[0] = 0x45;
  CHECK(gn::pure_judge(list, feed, level, words_of(gn::pure_claim(other, feed, level))) ==
        gn::Purity::unpure);
  // One pack named twice, the fold made to fit.
  std::vector<std::string> twice;
  twice.reserve(claim.size() + 1);
  for (size_t i = 0; i < claim.size(); ++i) {
    twice.push_back(claim[i]);
    if (i == 5) twice.push_back(claim[i]);
  }
  CHECK(gn::pure_judge(list, feed, level, twice) == gn::Purity::unpure);
  // Too short, and no mark.
  CHECK(gn::pure_judge(list, feed, level, words_of("cp 40 1 2 @")) == gn::Purity::unpure);
  std::vector<std::string> unmarked = claim;
  unmarked[4] = "0";
  CHECK(gn::pure_judge(list, feed, level, unmarked) == gn::Purity::unpure);
}

// A pack of the player's own that the server does not name is left out of the proof; a pack of the
// game that is missing or changed still fails it.
TEST(a_claim_holds_the_packs_the_server_names_alone) {
  const gn::PackList server = three_packs();
  std::string info;
  gn::packs_tell(server, info);
  const auto judged = [&](const gn::PackList& mine) {
    return gn::pure_judge(server, 9, 40,
                          words_of(gn::pure_claim(gn::packs_listed(mine, info), 9, 40)));
  };
  // Spare packs over the game's own, one of them with programs of its own; one pack held twice.
  gn::PackList mine = server;
  gn::Pack spare{"baseq3/zz-notes", {0x99}, gn::pack_id(std::vector<uint32_t>{0x99}), true, true};
  spare.wanted = true;
  mine.packs.insert(mine.packs.begin(), spare);
  mine.packs.push_back(mine.packs[1]);
  mine.packs.back().name = "baseq3/copy";
  mine.packs[3].wanted = false;  // the spare one's programs hid the game's
  CHECK(gn::pure_judge(server, 9, 40, words_of(gn::pure_claim(mine, 9, 40))) ==
        gn::Purity::unpure);
  const gn::PackList cut = gn::packs_listed(mine, info);
  CHECK(cut.packs.size() == 3 && cut.packs[0].name == "baseq3/arena" && cut.packs[2].wanted);
  CHECK(judged(mine) == gn::Purity::pure);
  // The game's own pack changed, and missing.
  gn::PackList changed = mine;
  changed.packs[3].sums[0] ^= 1;
  changed.packs[3].id = gn::pack_id(changed.packs[3].sums);
  CHECK(judged(changed) == gn::Purity::unpure);
  changed.packs.erase(changed.packs.begin() + 3);
  CHECK(judged(changed) == gn::Purity::unpure);
  // A server that checks none, or names none, leaves every pack.
  CHECK(gn::packs_listed(mine, "\\sv_pure\\0\\sv_paks\\5").packs.size() == 5);
  CHECK(gn::packs_listed(mine, "\\sv_pure\\1").packs.size() == 5);
}

TEST(a_file_goes_down_in_blocks_inside_a_window_and_again_after_a_second) {
  std::vector<uint8_t> file(gn::kSendBlock * 9 + 100);
  for (size_t i = 0; i < file.size(); i++) file[i] = uint8_t(i * 31 + (i >> 8));
  CHECK(gn::send_blocks(file.size()) == 11);
  CHECK(gn::send_blocks(0) == 1 && gn::send_blocks(gn::kSendBlock) == 2);
  CHECK(gn::send_budget(0, 50) == 1 && gn::send_budget(25000, 50) == 1);
  CHECK(gn::send_budget(100000, 50) == 3 && gn::send_budget(10'000'000, 100) == 4);

  gn::Sending s;
  s.name = "baseq3/arena.pk3";
  s.file = file;
  std::vector<uint8_t> got;
  int32_t told_size = -1, now = 0, empty_blocks = 0, awaited = 0;
  // What one message carried, read as a client reads it; acknowledged when `ack`.
  const auto round = [&](int most, bool ack) {
    std::vector<uint8_t> buffer(gn::kMaxMessage);
    gn::BitWriter w{buffer};
    gn::send_write(w, s, most, now);
    w.write_byte(gn::kSvcEnd);
    CHECK(!w.overflowed);
    gn::BitReader r{{buffer.data(), w.size()}};
    int blocks = 0;
    while (r.read_byte() == gn::kSvcDownload) {
      const int block = r.read_short() & 0xFFFF;
      if (block == 0) told_size = r.read_long();
      std::vector<uint8_t> bytes(size_t(r.read_short()));
      r.read_data(bytes);
      blocks++;
      if (!ack || block != awaited) continue;
      awaited++;
      got.insert(got.end(), bytes.begin(), bytes.end());
      empty_blocks += bytes.empty() ? 1 : 0;
      const gn::SendAck result = gn::send_ack(s, block, now);
      CHECK(result == (bytes.empty() ? gn::SendAck::done : gn::SendAck::more));
    }
    return blocks;
  };
  // Unacknowledged, eight blocks go and then none, until a second has passed.
  CHECK(round(3, false) == 3 && round(3, false) == 3 && round(3, false) == 2);
  CHECK(round(3, false) == 0);
  now += gn::kSendAgainMs + 1;
  CHECK(round(2, true) == 2);
  CHECK(told_size == int32_t(file.size()) && s.blocks_again == 8);
  for (int i = 0; i < 20 && !s.name.empty(); i++) round(2, true);
  CHECK(s.name.empty() && got == file && empty_blocks == 1);

  // An acknowledgement out of turn breaks it; a refusal is one block of words.
  s = gn::Sending{};
  s.name = "x";
  s.file = file;
  CHECK(gn::send_ack(s, 3, 0) == gn::SendAck::broken);
  s.refusal = "Not here.";
  std::vector<uint8_t> buffer(256);
  gn::BitWriter w{buffer};
  gn::send_write(w, s, 1, 0);
  gn::BitReader r{{buffer.data(), w.size()}};
  CHECK(r.read_byte() == gn::kSvcDownload && r.read_short() == 0 && r.read_long() == -1);
  CHECK(r.read_string() == "Not here." && s.name.empty());
}

TEST(a_map_pack_is_told_under_an_alias) {
  CHECK(gn::map_pack_alias("BaseQ3", "Q3CTFx") == "baseq3/maps-q3ctfx");
  CHECK(gn::map_pack_of_alias("baseq3/maps-q3ctfx") == "q3ctfx");
  CHECK(gn::map_pack_of_alias("baseq3/maps-q3ctfx.pk3") == "q3ctfx");
  CHECK(gn::map_pack_of_alias("baseq3/arena").empty() && gn::map_pack_of_alias("maps-").empty());
  gn::Pack pack;
  const std::vector<uint8_t> zip = ge::vfs::write_stored_zip(
      {{"maps/q3ctfx.bsp", text("map")}, {"empty.txt", {}}, {"vm/ui.qvm", text("m")}});
  CHECK(gn::pack_of_zip(kGame, "baseq3/maps-q3ctfx", zip, pack));
  CHECK(pack.name == "baseq3/maps-q3ctfx" && pack.sums.size() == 2 && pack.menus);
  CHECK(pack.id == gn::pack_id(pack.sums) && !pack.client_game && !pack.wanted);
  CHECK(!gn::pack_of_zip(kGame, "x", text("no zip"), pack));
}
