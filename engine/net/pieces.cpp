// A datagram in two pieces (pieces.hpp): the split, the slots they are joined in, and the word in
// the session's path.
//
// ge:summary Datagrams split in two for a small carrier and joined: the header, the slots
// ge:keywords net pieces split join fragment reassembly
// ge:skill net
// ge:test tests/net_pieces_test.cpp
#include "net/pieces.hpp"

#include <algorithm>

namespace ge::net {

namespace {

constexpr std::string_view kWord = "pieces=1";

}  // namespace

bool is_piece(const uint8_t* data, size_t size) {
  return size >= kPieceMark.size() && std::equal(kPieceMark.begin(), kPieceMark.end(), data);
}

bool pieces_hold(const PieceSplit& s, size_t size) {
  return s.most > kPieceHeader && size <= 2 * (s.most - kPieceHeader);
}

bool split_send(PieceSplit& s, const uint8_t* data, size_t size,
                const std::function<bool(const uint8_t*, size_t)>& send) {
  if (size <= s.most && !is_piece(data, size)) return send(data, size);
  if (!pieces_hold(s, size)) return false;
  const uint16_t number = s.number++;
  const size_t first = std::min(size, s.most - kPieceHeader);
  std::vector<uint8_t> piece;
  for (uint8_t place = 0; place < 2; place++) {
    piece.assign(kPieceMark.begin(), kPieceMark.end());
    piece.push_back(static_cast<uint8_t>(number & 0xff));
    piece.push_back(static_cast<uint8_t>(number >> 8));
    piece.push_back(place);
    piece.insert(piece.end(), place == 0 ? data : data + first,
                 place == 0 ? data + first : data + size);
    if (!send(piece.data(), piece.size())) return false;
  }
  return true;
}

bool join_piece(PieceJoin& j, const uint8_t* data, size_t size, std::vector<uint8_t>& whole) {
  if (!is_piece(data, size)) {
    whole.assign(data, data + size);
    return true;
  }
  if (size < kPieceHeader || data[6] > 1) return false;
  const auto number = static_cast<uint16_t>(data[4] | (data[5] << 8));
  const size_t place = data[6];
  PieceJoin::Slot& s = j.slots[number % j.slots.size()];
  if (!s.used || s.number != number) {
    // A number behind the slot's (they wrap) is a piece come too late.
    if (s.used && static_cast<uint16_t>(number - s.number) >= 0x8000) return false;
    s.used = true;
    s.number = number;
    s.have = {};
  }
  if (s.have[place]) return false;
  s.part[place].assign(data + kPieceHeader, data + size);
  s.have[place] = true;
  if (!s.have[0] || !s.have[1]) return false;
  whole = s.part[0];
  whole.insert(whole.end(), s.part[1].begin(), s.part[1].end());
  return true;
}

std::string with_pieces(std::string_view url) {
  std::string out(url);
  out += url.find('?') == std::string_view::npos ? '?' : '&';
  out += kWord;
  return out;
}

bool names_pieces(std::string_view path) {
  size_t at = path.find('?');
  while (at != std::string_view::npos) {
    const size_t next = path.find('&', at + 1);
    if (path.substr(at + 1, next == std::string_view::npos ? next : next - at - 1) == kWord)
      return true;
    at = next;
  }
  return false;
}

}  // namespace ge::net
