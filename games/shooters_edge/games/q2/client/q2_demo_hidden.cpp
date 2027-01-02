// Our own messages in a recording other programs play (q2_demo_hidden.hpp).
//
// ge:summary Quake II: our own messages written as stuffed comments, and read back
// ge:keywords q2 dm2 record q2_shared_block q2_hidden_bytes q2_own_message hidden comment
// ge:skill shooter replay
// ge:test tests/shooters_edge_q2_net_ours_test.cpp
#include "shooters_edge/games/q2/client/q2_demo_hidden.hpp"

#include <algorithm>
#include <string>

#include "net/http_fetch.hpp"
#include "shooters_edge/games/q2/client/q2_demo_dm2_internal.hpp"

namespace shooters_edge::client {

using namespace detail::q2_demo_dm2;

namespace {

constexpr std::string_view kHiddenWord = "//ge ";
// The most of our bytes in one line: in base64 it fits the protocol's largest block, and the
// string a client reads (2048 characters).
constexpr size_t kMostHidden = 1020;

// The recording being written: blocks filled one after another, none past `most`.
struct Blocks {
  std::vector<uint8_t>& out;
  size_t most = kMostBlock;
  size_t head = 0;  // where the block being filled has its length
  bool begun = false;
};

void end_block(Blocks& b) {
  if (!b.begun) return;
  const auto len = static_cast<uint32_t>(b.out.size() - b.head - 4);
  for (size_t k = 0; k < 4; k++) b.out[b.head + k] = static_cast<uint8_t>(len >> (8 * k));
  b.begun = false;
}

void put(Blocks& b, std::span<const uint8_t> piece) {
  if (piece.empty()) return;
  if (b.begun && b.out.size() - b.head - 4 + piece.size() > b.most) end_block(b);
  if (!b.begun) {
    b.head = b.out.size();
    b.out.resize(b.head + 4);
    b.begun = true;
  }
  b.out.insert(b.out.end(), piece.begin(), piece.end());
}

void hide(Blocks& b, std::span<const uint8_t> own) {
  if (own.empty()) return;
  std::string line(1, static_cast<char>(kStuffText));
  line += kHiddenWord;
  line += ge::net::base64_encode(own.data(), own.size());
  line += '\n';
  line += '\0';
  put(b, {reinterpret_cast<const uint8_t*>(line.data()), line.size()});
}

}  // namespace

bool q2_own_message(uint8_t id) {
  return id == kGeRoster || id == kGeWatched || (id >= kGeMatch && id <= kGeAccountKey);
}

void q2_shared_block(std::span<const uint8_t> block, std::span<const DemoSpan> spans,
                     std::span<const uint8_t> own, int protocol, std::vector<uint8_t>& out) {
  Blocks b{.out = out,
           .most = static_cast<size_t>(ext_of(protocol) > 0 ? kMostBlockExt : kMostBlock)};
  std::vector<uint8_t> run;  // our messages one after another, in one line
  for (const DemoSpan& s : spans) {
    const std::span<const uint8_t> message = block.subspan(s.at, s.end - s.at);
    if (!q2_own_message(s.id)) {
      hide(b, run);
      run.clear();
      put(b, message);
      continue;
    }
    if (s.id == kGeSheet || s.id == kGeOrigin || s.id == kGeAccountKey) continue;
    if (message.size() > kMostHidden) continue;  // none of ours is, but the sheet's
    if (run.size() + message.size() > kMostHidden) {
      hide(b, run);
      run.clear();
    }
    run.insert(run.end(), message.begin(), message.end());
  }
  hide(b, run);
  if (own.size() <= kMostHidden) hide(b, own);
  end_block(b);
}

std::vector<uint8_t> q2_roster_block(std::span<const Q2RosterRow> rows) {
  const size_t n = std::min<size_t>(rows.size(), 32);
  std::vector<uint8_t> own = {static_cast<uint8_t>(kGeRoster), static_cast<uint8_t>(n)};
  const auto i16 = [&own](int v) {
    const auto u = static_cast<uint16_t>(static_cast<int16_t>(std::clamp(v, -32768, 32767)));
    own.push_back(static_cast<uint8_t>(u & 255));
    own.push_back(static_cast<uint8_t>(u >> 8));
  };
  for (const Q2RosterRow& r : rows.first(n)) {
    own.push_back(static_cast<uint8_t>(r.slot));
    i16(r.frags);
    i16(r.ping_ms);
  }
  std::vector<uint8_t> out;
  q2_shared_block({}, {}, own, 34, out);
  out.erase(out.begin(), out.begin() + 4);  // its length
  return out;
}

void q2_line_block(std::string_view line, std::vector<uint8_t>& out) {
  constexpr uint8_t kStuffText = 11;
  const auto n = static_cast<uint32_t>(line.size() + 2);  // the id, the line, its zero
  for (int k = 0; k < 4; k++) out.push_back(static_cast<uint8_t>(n >> (8 * k)));
  out.push_back(kStuffText);
  out.insert(out.end(), line.begin(), line.end());
  out.push_back(0);
}

bool q2_hidden_bytes(std::string_view line, std::vector<uint8_t>& out) {
  if (!line.starts_with(kHiddenWord)) return false;
  line.remove_prefix(kHiddenWord.size());
  while (!line.empty() && line.back() == '\n') line.remove_suffix(1);
  return ge::net::base64_decode(line, out);
}

}  // namespace shooters_edge::client
