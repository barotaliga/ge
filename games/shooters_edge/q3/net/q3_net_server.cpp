// The server end's working: connectionless packets answered, slots taken and freed, messages
// built (the acknowledged command, the commands still owed, a game state or a snapshot) and sent
// through each slot's channel, a client's messages read into events.
//
// ge:summary Quake III Arena's server end: the handshake, slots, messages out, client messages in
// ge:keywords q3 server-end handshake challenge connect gamestate snapshot delta-base reliable
// ge:keywords usercmd rate zombie timeout config-string
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_net_test.cpp
#include "shooters_edge/q3/net/q3_net_server.hpp"

#include <algorithm>
#include <cstring>

#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/server/q3_client_message.hpp"

namespace shooters_edge::net {

namespace {

using ge::net::Address;

constexpr int32_t kIdleSnapshotMs = 1000;  // between the empty snapshots of a client not active
constexpr size_t kRateHeaderBytes = 48;    // what a datagram costs a rate beside its bytes
constexpr size_t kRateMostBytes = 1500;
constexpr size_t kStringPiece =
    ge::gen3::kMaxString - 24;           // a long config string's piece, its end in
constexpr int32_t kCommandGapMs = 1000;  // flood protection's pace
// A client still naming the old level this long after its game state went out is sent it again.
constexpr int32_t kGameStateAgainMs = 2000;

// An address no router carries past its own network: IPv4's private, link-local and loopback
// blocks, and IPv6's loopback, link-local and unique local ones.
struct Block {
  uint32_t prefix;
  int bits;
};
constexpr Block kOwnBlocks[] = {
    {0x0a000000u, 8}, {0xac100000u, 12}, {0xc0a80000u, 16}, {0xa9fe0000u, 16}, {0x7f000000u, 8}};

bool on_own_network(const ge::net::Address& a) {
  if (a.family == ge::net::Family::ipv4) {
    uint32_t host = 0;
    for (int i = 0; i < 4; i++) host = host << 8 | a.bytes[i];
    for (const Block& block : kOwnBlocks)
      if ((host ^ block.prefix) >> (32 - block.bits) == 0) return true;
    return false;
  }
  if (a.family != ge::net::Family::ipv6) return false;
  // The first sixteen bits name the block: link-local is their top ten, unique local their top
  // seven; loopback is all zero up to a last one.
  const unsigned top = unsigned(a.bytes[0]) << 8 | a.bytes[1];
  if (top >> 6 == 0x3fa || top >> 9 == 0x7e) return true;
  const std::span<const uint8_t> all(a.bytes);
  return all.back() == 1 && std::count(all.begin(), all.end(), 0) == std::ptrdiff_t(all.size() - 1);
}

bool unpaced(const Q3ServerEnd& end, const Q3ServerSlot& slot) {
  return end.config.lan_force_rate && on_own_network(slot.address);
}

int32_t rate_ms(const Q3ServerEnd& end, const Q3ServerSlot& slot, size_t bytes) {
  if (unpaced(end, slot)) return 0;
  int32_t rate = slot.rate;
  if (end.config.max_rate > 0) rate = std::min(rate, std::max(1000, end.config.max_rate));
  return int32_t((std::min(bytes, kRateMostBytes) + kRateHeaderBytes) * 1000 / size_t(rate));
}

// A line about a client's channel for the server's console; a console nobody reads is not let
// grow without end.
void note(Q3ServerEnd& end, const Q3ServerSlot& slot, const std::string& what) {
  if (end.channel_notes.size() < 512)
    end.channel_notes.push_back(ge::net::to_string(slot.address) + " " + what);
}

// A line for the server's own console; an owner that never reads them keeps the newest few.
void tell_console(Q3ServerEnd& end, std::string line) {
  constexpr size_t kMostNotes = 256;
  if (end.notes.size() >= kMostNotes) end.notes.erase(end.notes.begin());
  end.notes.push_back(std::move(line));
}

void put(Q3ServerEnd& end, Q3ServerSlot& slot, std::span<const uint8_t> datagram) {
  slot.bytes_out += datagram.size();
  if (end.config.show_packets)
    note(
        end, slot,
        "out: " + std::to_string(datagram.size()) + " bytes, message " +
            std::to_string(slot.channel.outgoing_sequence - (slot.channel.sending_pieces ? 0 : 1)) +
            (slot.channel.sending_pieces ? ", a piece" : ""));
  end.send(slot.address, datagram);
}

void put_text(Q3ServerEnd& end, const Address& to, std::string_view text) {
  const std::vector<uint8_t> packet = ge::gen3::oob_text(text);
  end.send(to, packet);
}

// The sequence the next message handed to `transmit` will have.
int32_t next_sequence(const Q3ServerSlot& slot) {
  return slot.channel.outgoing_sequence +
         (slot.channel.sending_pieces ? 1 + int32_t(slot.waiting.size()) : 0);
}

// A message masked for the sequence it gets and put on the channel.
void transmit_now(Q3ServerEnd& end, Q3ServerSlot& slot, std::vector<uint8_t>& message) {
  ge::gen3::mask_server_message(message, slot.challenge, slot.channel.outgoing_sequence,
                                slot.client_command_text);
  uint8_t out[ge::gen3::kMaxPacket];
  const size_t n = ge::gen3::channel_transmit(slot.channel, message, out);
  if (n) put(end, slot, {out, n});
}

void next_piece(Q3ServerEnd& end, Q3ServerSlot& slot) {
  uint8_t out[ge::gen3::kMaxPacket];
  const size_t n = ge::gen3::channel_next_piece(slot.channel, out);
  if (n) put(end, slot, {out, n});
  if (!slot.channel.sending_pieces && !slot.waiting.empty()) {
    std::vector<uint8_t> message = std::move(slot.waiting.front());
    slot.waiting.pop_front();
    transmit_now(end, slot, message);
  }
}

// A finished message on its way (behind the pieces still going out, if any), and the slot's
// next snapshot paced by it.
void transmit(Q3ServerEnd& end, Q3ServerSlot& slot, std::span<const uint8_t> message,
              int32_t now_ms) {
  Q3SentFrame& frame = slot.frames[size_t(next_sequence(slot) & (ge::gen3::kSnapshotBackup - 1))];
  frame.message = next_sequence(slot);
  frame.sent_ms = now_ms;
  frame.acknowledged_ms = -1;
  frame.bytes = int32_t(message.size());
  if (end.on_sent) end.on_sent(int(&slot - end.slots.data()), next_sequence(slot), message);
  std::vector<uint8_t> copy(message.begin(), message.end());
  if (slot.channel.sending_pieces) {
    slot.waiting.push_back(std::move(copy));
    next_piece(end, slot);
  } else {
    transmit_now(end, slot, copy);
  }
  int32_t wait = rate_ms(end, slot, message.size());
  slot.rate_delayed = wait >= slot.snapshot_ms;
  if (!slot.rate_delayed) wait = unpaced(end, slot) ? 0 : slot.snapshot_ms;
  // A loading client's empty snapshots come a second apart, unless a pack rides them.
  if (slot.state != Q3SlotState::active && slot.sending.name.empty())
    wait = std::max(wait, kIdleSnapshotMs);
  slot.next_snapshot_ms = now_ms + wait;
  // A message going out in pieces: the rest are paced by the rate alone, not by the second
  // between a loading client's empty snapshots.
  if (slot.channel.sending_pieces)
    slot.next_piece_ms =
        now_ms + rate_ms(end, slot, slot.channel.unsent.size() - slot.channel.unsent_at);
}

// What every message starts with: the last client command taken, the commands still owed.
void begin_message(ge::gen3::BitWriter& w, Q3ServerSlot& slot) {
  w.write_long(slot.client_command);
  for (int32_t c = slot.command_acknowledged + 1; c <= slot.command_sequence; c++) {
    q3_write_server_command(w, c, slot.commands[size_t(c & (ge::gen3::kReliableCommands - 1))]);
    slot.command_sends++;
  }
}

void add_command(Q3ServerEnd& end, int index, std::string_view text) {
  Q3ServerSlot& slot = end.slots[size_t(index)];
  slot.command_sequence++;
  // One past what the ring holds unacknowledged (exactly: the drop's own words then pass).
  if (slot.command_sequence - slot.command_acknowledged == ge::gen3::kReliableCommands + 1) {
    q3_server_drop(end, index, "Server command overflow");
    return;
  }
  slot.commands[size_t(slot.command_sequence & (ge::gen3::kReliableCommands - 1))] =
      ge::gen3::wire_text(text);
}

void send_game_state(Q3ServerEnd& end, int index, int32_t now_ms) {
  Q3ServerSlot& slot = end.slots[size_t(index)];
  slot.state = Q3SlotState::primed;
  slot.pure_claimed = slot.pure_proved = false;
  slot.game_state_message = next_sequence(slot);
  slot.game_state_ms = now_ms;
  std::vector<uint8_t> buffer(ge::gen3::kMaxMessage);
  ge::gen3::BitWriter w{buffer};
  begin_message(w, slot);
  end.game.command_sequence = slot.command_sequence;
  end.game.client = index;
  q3_write_game_state(w, end.game);
  w.write_byte(ge::gen3::kSvcEnd);
  if (w.overflowed) {
    q3_server_drop(end, index, "The level's game state does not fit a message");
    return;
  }
  slot.game_states++;
  transmit(end, slot, {buffer.data(), w.size()}, now_ms);
}

// A snapshot message to `slot`: `snap`, or the empty one of a client not active.
void send_snapshot(Q3ServerEnd& end, int index, const Q3SnapshotOut* snap, int32_t now_ms) {
  Q3ServerSlot& slot = end.slots[size_t(index)];
  const int32_t sequence = next_sequence(slot);
  Q3SentFrame& frame = slot.frames[size_t(sequence & (ge::gen3::kSnapshotBackup - 1))];
  frame.player = snap ? *snap->player : Q3PlayerState{};
  frame.area_bytes = snap ? uint8_t(std::min(snap->areas.size(), size_t(ge::gen3::kAreaBytes))) : 0;
  if (frame.area_bytes) std::memcpy(frame.areas, snap->areas.data(), frame.area_bytes);
  frame.entities.clear();
  if (snap) {
    const size_t count = std::min(snap->entities.size(), size_t(kQ3SnapshotEntities));
    frame.entities.assign(snap->entities.begin(), snap->entities.begin() + ptrdiff_t(count));
  }
  frame.entities_before = slot.entities_sent;
  slot.entities_sent += int64_t(frame.entities.size());

  // The base: the snapshot the client acknowledged, while both ends still hold it.
  const Q3SentFrame* base = nullptr;
  int back = 0;
  if (slot.state == Q3SlotState::active && slot.delta_message > 0 &&
      sequence - slot.delta_message < ge::gen3::kSnapshotBackup - 3) {
    const Q3SentFrame& old =
        slot.frames[size_t(slot.delta_message & (ge::gen3::kSnapshotBackup - 1))];
    if (frame.entities_before - old.entities_before <= ge::gen3::kStreamEntities - 128) {
      base = &old;
      back = sequence - slot.delta_message;
    }
  }
  Q3SnapshotOut to;
  if (snap) {
    slot.game_time_sent = snap->server_time;
    slot.game_time_sent_ms = now_ms;
    slot.game_time_known = true;
  }
  // The game's clock and the end's are two; a client that has seen the game's must never be
  // shown an earlier time, or it leaves with a fault before it reads why it was let go.
  to.server_time = snap                   ? snap->server_time
                   : slot.game_time_known ? slot.game_time_sent + (now_ms - slot.game_time_sent_ms)
                                          : now_ms;
  to.flags = uint8_t(end.snapshot_bit | (slot.rate_delayed ? ge::gen3::kSnapRateDelayed : 0) |
                     (slot.state != Q3SlotState::active ? ge::gen3::kSnapNotActive : 0));
  to.areas = {frame.areas, frame.area_bytes};
  to.player = &frame.player;
  to.entities = frame.entities;
  Q3SnapshotOut from;
  if (base) {
    from.areas = {base->areas, base->area_bytes};
    from.player = &base->player;
    from.entities = base->entities;
  }

  // The whole message; without its snapshot when that does not fit; bare when even the commands
  // owed do not (they then stay owed).
  uint8_t buffer[ge::gen3::kMaxMessage];
  ge::gen3::BitWriter w{buffer};
  for (int attempt = 0; attempt < 3; attempt++) {
    w = ge::gen3::BitWriter{buffer};
    if (attempt < 2)
      begin_message(w, slot);
    else
      w.write_long(slot.client_command);
    if (attempt == 0) q3_write_snapshot(w, to, base ? &from : nullptr, back, end.game.baselines);
    // A pack going down rides the whole message alone; its state moves only when that fits.
    ge::gen3::Sending going = slot.sending;
    if (attempt == 0)
      ge::gen3::send_write(w, going, ge::gen3::send_budget(slot.rate, slot.snapshot_ms), now_ms);
    for (int32_t pad = 0; attempt == 0 && pad < end.config.pad_packets; pad++)
      w.write_byte(ge::gen3::kSvcNop);
    w.write_byte(ge::gen3::kSvcEnd);
    if (!w.overflowed) {
      if (attempt == 0) slot.sending = going;
      break;
    }
  }
  if (snap) (base ? slot.snapshots_delta : slot.snapshots_whole)++;
  transmit(end, slot, {buffer, w.size()}, now_ms);
}

// A number a client's info names under `key`, held to [low, high]; `unset` when it names none.
int32_t info_number(const std::string& info, std::string_view key, int32_t unset, int32_t low,
                    int32_t high) {
  const std::string text = ge::gen3::packet_info_value(info, key);
  return text.empty() ? unset : std::clamp(ge::gen3::packet_number(text), low, high);
}

// What the end itself reads of a client's info, and the two keys it keeps honest: where the
// client is, and a handicap that is a percentage.
void apply_info(Q3ServerSlot& slot) {
  std::string& info = slot.info;
  if (ge::gen3::packet_info_value(info, "ip").empty())
    ge::gen3::packet_info_set(info, "ip", ge::net::to_string(slot.address));
  if (const std::string given = ge::gen3::packet_info_value(info, "handicap"); !given.empty()) {
    const bool a_percentage = given.size() <= 4 && info_number(info, "handicap", 0, 0, 101) >= 1 &&
                              info_number(info, "handicap", 0, 0, 101) <= 100;
    if (!a_percentage) ge::gen3::packet_info_set(info, "handicap", "100");
  }
  slot.snapshot_ms = 1000 / info_number(info, "snaps", 20, 1, 30);
  slot.rate = info_number(info, "rate", 3000, 1000, 90000);
  slot.name = ge::gen3::packet_info_value(info, "name");
}

void event(Q3ServerEnd& end, Q3ServerEvent::Kind kind, int slot, std::string text = {},
           const Q3Command& move = {}) {
  if (kind == Q3ServerEvent::Kind::dropped && end.on_gone) end.on_gone(slot);
  end.events.push_back({kind, slot, std::move(text), move});
}

bool same_client(const Q3ServerSlot& slot, const Address& from, uint16_t qport) {
  return slot.state != Q3SlotState::free && ge::net::same_host(from, slot.address) &&
         (slot.channel.qport == qport || from.port == slot.address.port);
}

void answer_challenge(Q3ServerEnd& end, const Address& from, std::string_view asked,
                      int32_t now_ms) {
  // The one this address holds and has not used, or the oldest's place.
  size_t at = end.challenges.size(), oldest = 0;
  for (size_t i = 0; i < end.challenges.size(); i++) {
    const Q3ServerEnd::Challenge& c = end.challenges[i];
    if (c.ms >= 0 && !c.connected && c.address == from) {
      at = i;
      break;
    }
    if (c.ms < end.challenges[oldest].ms) oldest = i;
  }
  if (at == end.challenges.size()) {
    at = oldest;
    Q3ServerEnd::Challenge& c = end.challenges[at];
    c.challenge = int32_t(uint32_t(ge::core::next(end.rng) * 4294967296.0) ^ uint32_t(now_ms));
    c.address = from;
    c.ms = now_ms;
    c.connected = false;
  }
  end.challenges_sent++;
  std::string answer = "challengeResponse " + std::to_string(end.challenges[at].challenge);
  if (end.offer) {
    const std::string words = end.offer(from, asked);
    if (!words.empty()) answer += " " + words;
  }
  put_text(end, from, answer);
}

void refuse(Q3ServerEnd& end, const Address& from, std::string_view why) {
  end.refused++;
  std::string text = "print\n";
  text += why;
  text += '\n';
  put_text(end, from, text);
}

void answer_connect(Q3ServerEnd& end, const Address& from, std::string_view sent_info,
                    int32_t now_ms) {
  std::string info(sent_info.substr(0, ge::gen3::kInfoChars - 1));
  if (ge::gen3::packet_number(ge::gen3::packet_info_value(info, "protocol")) != kQ3Protocol) {
    refuse(end, from, "Server uses protocol version " + std::to_string(kQ3Protocol) + ".");
    return;
  }
  const int32_t challenge = ge::gen3::packet_number(ge::gen3::packet_info_value(info, "challenge"));
  const uint16_t qport =
      uint16_t(ge::gen3::packet_number(ge::gen3::packet_info_value(info, "qport")));
  int index = -1;
  for (size_t i = 0; i < end.slots.size() && index < 0; i++)
    if (same_client(end.slots[i], from, qport)) index = int(i);
  if (index >= 0) {
    Q3ServerSlot& held = end.slots[size_t(index)];
    // The connect we took, sent again because nothing of ours reached the client: the answer
    // once more, the place as it is.
    if (held.challenge == challenge && held.messages_in == 0 &&
        (held.state == Q3SlotState::connected || held.state == Q3SlotState::primed)) {
      put_text(end, from, "connectResponse");
      return;
    }
    // The same client again too soon: left unanswered.
    if (now_ms - held.connected_ms < end.config.reconnect_ms) return;
  }

  Q3ServerEnd::Challenge* held = nullptr;
  for (Q3ServerEnd::Challenge& c : end.challenges)
    if (c.ms >= 0 && c.address == from && c.challenge == challenge) held = &c;
  if (!held) {
    refuse(end, from, "No or bad challenge for address.");
    return;
  }
  // A first connect on this challenge is held to the ping limits by the handshake's round trip;
  // one turned away asks for a new challenge and is measured again.
  if (!held->connected && !on_own_network(from)) {
    const int32_t trip = now_ms - held->ms;
    const bool too_near = end.config.min_ping > 0 && trip < end.config.min_ping;
    const bool too_far = end.config.max_ping > 0 && trip > end.config.max_ping;
    if (too_near || too_far) {
      held->ms = -1;
      refuse(end, from,
             too_near ? "This server takes high pings only." : "This server takes low pings only.");
      return;
    }
  }
  ge::gen3::packet_info_set(info, "ip", ge::net::to_string(from));
  held->connected = true;

  // The reserved slots come first, and only the private password is seated in them.
  const bool invited = !end.config.private_password.empty() &&
                       ge::gen3::packet_info_value(info, "password") == end.config.private_password;
  const size_t first = invited ? 0 : size_t(std::clamp(end.config.private_clients, 0, 64));
  for (size_t i = first; i < end.slots.size() && index < 0; i++)
    if (end.slots[i].state == Q3SlotState::free && ((end.bots >> i) & 1u) == 0) index = int(i);
  if (index < 0 && q3_this_machine(from)) {
    // The window's own player is never left out by bots: with every seat past the reserved ones a
    // bot's, the last one goes; with a person in any of them, the player is told why.
    size_t bots = 0;
    for (size_t i = first; i < end.slots.size(); i++)
      bots += end.slots[i].state == Q3SlotState::free && ((end.bots >> i) & 1u) != 0 ? 1 : 0;
    const int last = int(end.slots.size()) - 1;
    if (bots == 0 || bots < end.slots.size() - first || !end.make_room || !end.make_room(last) ||
        ((end.bots >> last) & 1u) != 0) {
      refuse(end, from, "Server is full on local connect.");
      return;
    }
    index = last;
  }
  if (index < 0) {
    refuse(end, from, "Server is full.");
    return;
  }
  Q3ServerSlot& slot = end.slots[size_t(index)];
  // A client that connects again starts over; the game hears the old one leave first.
  if (slot.state >= Q3SlotState::connected) {
    tell_console(end, ge::net::to_string(from) + " connects again.");
    event(end, Q3ServerEvent::Kind::dropped, index, "connected again");
  }
  slot = Q3ServerSlot{};
  slot.address = from;
  slot.challenge = challenge;
  slot.channel.qport = qport;
  slot.info = std::move(info);
  if (end.admit) {
    const std::string why = end.admit(index, slot.info);
    if (!why.empty()) {
      refuse(end, from, why);
      slot = Q3ServerSlot{};
      return;
    }
  }
  apply_info(slot);
  slot.state = Q3SlotState::connected;
  slot.next_snapshot_ms = slot.last_packet_ms = slot.connected_ms = now_ms;
  end.connects++;
  tell_console(end, "Client " + std::to_string(index) + " connecting, its challenge answered in " +
                        std::to_string(now_ms - held->ms) + " ms.");
  put_text(end, from, "connectResponse");
  event(end, Q3ServerEvent::Kind::connected, index, slot.info);
}

// One client command off the message. False when the message's rest is not to be read.
// A client's proof of its packs, on a pure server.
void take_claim(Q3ServerEnd& end, int index, const std::vector<std::string>& words) {
  if (!end.packs.pure) return;
  Q3ServerSlot& slot = end.slots[size_t(index)];
  const ge::gen3::Purity purity =
      ge::gen3::pure_judge(end.packs, end.game.checksum_feed, end.proof_level_id, words);
  if (purity == ge::gen3::Purity::stale) return;
  slot.pure_claimed = true;
  slot.pure_proved = purity == ge::gen3::Purity::pure;
  if (slot.pure_proved) return;
  end.unpure++;
  q3_server_drop(end, index,
                 "This server checks game files, and yours differ from its own. Remove added "
                 "pk3 files from the game folder, or let the game download the server's.");
}

// A client asks for the pack `name` ("baseq3/arena.pk3"): it goes, or the next message says
// why not.
void start_sending(Q3ServerEnd& end, Q3ServerSlot& slot, const std::string& name) {
  slot.sending = ge::gen3::Sending{};
  slot.sending.name = name;
  const std::string bare = name.size() > 4 ? name.substr(0, name.size() - 4) : name;
  if (q3_stock_pack(bare)) {
    slot.sending.refusal = "\"" + name + "\" is part of the game itself and is not sent.";
  } else if (!end.packs.sends || !end.pack_bytes) {
    slot.sending.refusal = "This server does not send files. Get \"" + name +
                           "\" elsewhere and put it in the game folder.";
    // A server that checks no files lets a client play without the pack.
    if (!end.packs.pure)
      slot.sending.refusal +=
          " It does not check files either: turn your downloads off "
          "(cl_allowDownload 0) and you may join without it.";
  } else {
    slot.sending.file = end.pack_bytes(name);
    if (slot.sending.file.empty())
      slot.sending.refusal = "The server does not hold \"" + name + "\".";
  }
  const std::string who = "Client " + std::to_string(&slot - end.slots.data());
  tell_console(end, slot.sending.refusal.empty()
                        ? who + " is sent \"" + name + "\"."
                        : who + " asked for \"" + name + "\": " + slot.sending.refusal);
}

bool take_command(Q3ServerEnd& end, int index, ge::gen3::BitReader& r, int32_t now_ms) {
  Q3ServerSlot& slot = end.slots[size_t(index)];
  int32_t sequence = 0;
  std::string text;
  ge::gen3::read_client_command(r, sequence, text);
  if (slot.client_command >= sequence) return true;  // a repeat
  if (sequence > slot.client_command + 1) {
    q3_server_drop(end, index, "Lost reliable commands");
    return false;
  }
  const bool flooding = end.config.flood_protect && slot.state == Q3SlotState::active &&
                        now_ms < slot.next_command_ms;
  slot.next_command_ms = now_ms + kCommandGapMs;

  std::vector<std::string> words;
  ge::gen3::line_words(text, words);
  const std::string_view word = words.empty() ? std::string_view() : words[0];
  if (word == "userinfo") {
    slot.info = words.size() > 1 ? words[1].substr(0, ge::gen3::kInfoChars - 1) : std::string();
    apply_info(slot);
    event(end, Q3ServerEvent::Kind::info_changed, index, slot.info);
  } else if (word == "disconnect") {
    q3_server_drop(end, index, "disconnected");
  } else if (word == "donedl") {
    // Its downloads are done: the level may have moved on meanwhile.
    send_game_state(end, index, now_ms);
  } else if (word == "cp") {
    take_claim(end, index, words);
  } else if (word == "vdr") {
    slot.pure_claimed = slot.pure_proved = false;
  } else if (word == "download") {
    start_sending(end, slot, words.size() > 1 ? words[1] : std::string());
  } else if (word == "nextdl") {
    const ge::gen3::SendAck ack = ge::gen3::send_ack(
        slot.sending, words.size() > 1 ? ge::gen3::read_int(words[1]) : -1, now_ms);
    if (ack == ge::gen3::SendAck::done) {
      end.packs_sent++;
      tell_console(end, "Client " + std::to_string(index) + " has \"" + slot.sending.name + "\".");
    }
    if (ack == ge::gen3::SendAck::broken) q3_server_drop(end, index, "The download lost its place");
  } else if (word == "stopdl") {
    slot.sending = ge::gen3::Sending{};
  } else if (!flooding) {
    event(end, Q3ServerEvent::Kind::command, index, text);
  }
  slot.client_command = sequence;
  slot.client_command_text = std::move(text);
  return true;
}

void take_moves(Q3ServerEnd& end, int index, ge::gen3::BitReader& r, bool delta, int32_t now_ms) {
  Q3ServerSlot& slot = end.slots[size_t(index)];
  slot.delta_message = delta ? slot.message_acknowledged : -1;
  Q3Command moves[ge::gen3::kMovesAMessage];
  const uint32_t key = ge::gen3::move_key(
      end.game.checksum_feed, slot.message_acknowledged,
      slot.commands[size_t(slot.command_acknowledged & (ge::gen3::kReliableCommands - 1))]);
  const int count = q3_read_client_moves(r, key, moves);
  if (count == 0) {
    end.damaged++;
    return;
  }
  // A snapshot's time to its client is the time to the FIRST packet that acknowledges it: the
  // packets after it, until the next snapshot lands, name the same one.
  if (Q3SentFrame& told =
          slot.frames[size_t(slot.message_acknowledged & (ge::gen3::kSnapshotBackup - 1))];
      told.acknowledged_ms < 0)
    told.acknowledged_ms = now_ms;
  // A pure server lets nobody in before the proof: a game state's answer may be lost with the
  // proof in it, and an active client that never claimed is told the level again.
  if (end.packs.pure && !slot.pure_claimed) {
    if (slot.state == Q3SlotState::active) send_game_state(end, index, now_ms);
    return;
  }
  // The first move after a game state puts the client in the game.
  if (slot.state == Q3SlotState::primed) {
    slot.state = Q3SlotState::active;
    slot.delta_message = -1;
    slot.next_snapshot_ms = now_ms;
    slot.last_move = moves[0];
    event(end, Q3ServerEvent::Kind::began, index, {}, moves[0]);
  }
  if (slot.state != Q3SlotState::active) {
    slot.delta_message = -1;
    return;
  }
  for (int i = 0; i < count; i++) {
    // From before a restart, or one already run (a client sends its last few again).
    if (moves[i].server_time > moves[count - 1].server_time) continue;
    if (moves[i].server_time <= slot.last_move.server_time) continue;
    slot.last_move = moves[i];
    slot.moves_in++;
    event(end, Q3ServerEvent::Kind::move, index, {}, moves[i]);
  }
}

void take_message(Q3ServerEnd& end, int index, std::span<const uint8_t> message, int32_t now_ms) {
  Q3ServerSlot& slot = end.slots[size_t(index)];
  slot.messages_in++;
  ge::gen3::BitReader r{message};
  ge::gen3::ClientHead head;
  ge::gen3::read_client_head(r, head);
  slot.message_acknowledged = head.message_acknowledged;
  if (head.message_acknowledged < 0) return;
  slot.command_acknowledged = head.command_acknowledged;
  // Numbers no client of ours could mean: left unanswered, and nothing is owed again for them.
  if (slot.command_acknowledged < slot.command_sequence - ge::gen3::kReliableCommands) {
    slot.command_acknowledged = slot.command_sequence;
    return;
  }
  if (head.server_id != end.server_id) {
    // Written before the restart reached the client: let it pass.
    if (head.server_id >= end.restarted_server_id && head.server_id < end.server_id) return;
    // It has messages past the game state we sent, and still does not know the level; or it
    // has heard nothing since, and what it would acknowledge may be lost with the rest.
    if (head.message_acknowledged > slot.game_state_message ||
        (!slot.channel.sending_pieces && now_ms - slot.game_state_ms >= kGameStateAgainMs))
      send_game_state(end, index, now_ms);
    return;
  }
  int op = ge::gen3::read_client_op(r);
  for (; op == ge::gen3::kClcCommand; op = ge::gen3::read_client_op(r)) {
    if (!take_command(end, index, r, now_ms)) return;
    if (slot.state == Q3SlotState::zombie) return;
  }
  if (op == ge::gen3::kClcMove || op == ge::gen3::kClcMoveNoDelta)
    take_moves(end, index, r, op == ge::gen3::kClcMove, now_ms);
  else if (op != ge::gen3::kClcEnd)
    end.damaged++;
}

}  // namespace

const char* q3_slot_state_name(Q3SlotState s) {
  switch (s) {
    case Q3SlotState::free:
      return "free";
    case Q3SlotState::zombie:
      return "zombie";
    case Q3SlotState::connected:
      return "connected";
    case Q3SlotState::primed:
      return "primed";
    case Q3SlotState::active:
      return "active";
  }
  return "?";
}

void q3_server_start(Q3ServerEnd& end, const Q3ServerConfig& config, Q3Send send) {
  end = Q3ServerEnd{};
  end.config = config;
  end.config.max_clients = std::clamp(config.max_clients, 1, ge::classic::kQ3MaxClients);
  end.send = std::move(send);
  end.slots.resize(size_t(end.config.max_clients));
  end.challenges.resize(size_t(kQ3Challenges));
  end.rng = ge::core::make_rng(config.seed);
}

bool q3_server_set_seats(Q3ServerEnd& end, int seats, std::string& error) {
  seats = std::clamp(seats, 1, ge::classic::kQ3MaxClients);
  for (size_t n = size_t(seats); n < end.slots.size(); n++)
    if (end.slots[n].state != Q3SlotState::free) {
      error = "a player sits in a seat past " + std::to_string(seats) +
              ": the seats stay until they leave";
      return false;
    }
  end.slots.resize(size_t(seats));
  end.config.max_clients = seats;
  end.config.private_clients = std::min(end.config.private_clients, seats);
  return true;
}

void q3_server_level(Q3ServerEnd& end, int32_t server_id) {
  end.server_id = end.restarted_server_id = server_id;
  end.snapshot_bit ^= ge::gen3::kSnapServerCount;
  // A pure level's proofs are folded with a number no client saw before.
  end.proof_level_id = server_id;
  if (end.packs.pure)
    end.game.checksum_feed = int32_t(uint32_t(ge::core::next(end.rng) * 4294967295.0) | 1u);
  for (Q3ServerSlot& slot : end.slots)
    if (slot.state >= Q3SlotState::connected) {
      slot.state = Q3SlotState::connected;
      slot.game_time_known = false;  // a new level's clock is its own
    }
}

void q3_server_restart(Q3ServerEnd& end, int32_t server_id) {
  end.restarted_server_id = end.server_id;
  end.server_id = server_id;
  end.snapshot_bit ^= ge::gen3::kSnapServerCount;
}

ge::gen3::BrowseFacts q3_server_browse_facts(const Q3ServerEnd& end) {
  ge::gen3::BrowseFacts facts;
  facts.server_info = end.game.strings[kQ3CsServerInfo];
  facts.host_name = ge::gen3::packet_info_value(facts.server_info, "sv_hostname");
  facts.map = ge::gen3::packet_info_value(facts.server_info, "mapname");
  facts.max_clients = std::max(end.config.max_clients - std::max(end.config.private_clients, 0), 0);
  facts.game_type =
      ge::gen3::read_int(ge::gen3::packet_info_value(facts.server_info, "g_gametype"));
  facts.pure = end.pure;
  facts.game_folder = end.game_folder;
  facts.min_ping = end.config.min_ping;
  facts.max_ping = end.config.max_ping;
  for (size_t n = 0; n < end.slots.size(); n++) {
    const Q3ServerSlot& slot = end.slots[n];
    const bool bot = n < 64 && ((end.bots >> n) & 1U) != 0;
    if (slot.state >= Q3SlotState::connected || bot)
      facts.players.push_back({slot.score, slot.ping, slot.name});
  }
  return facts;
}

namespace {

// What follows the password in an `rcon` packet's line, as written: the line the console runs.
std::string_view rcon_line(std::string_view text) {
  const auto blanks = [&text] {
    while (!text.empty() && static_cast<unsigned char>(text.front()) <= ' ') text.remove_prefix(1);
  };
  const auto word = [&text] {
    if (!text.empty() && text.front() == '"') {
      const size_t close = text.find('"', 1);
      text.remove_prefix(close == std::string_view::npos ? text.size() : close + 1);
      return;
    }
    while (!text.empty() && static_cast<unsigned char>(text.front()) > ' ') text.remove_prefix(1);
  };
  blanks(), word();  // the packet's own word
  blanks(), word();  // the password
  blanks();
  return text;
}

void take_rcon(Q3ServerEnd& end, const Address& from, const ge::gen3::OobPacket& packet,
               int32_t now_ms) {
  if (end.rcon_read && now_ms - end.rcon_ms < end.config.rcon_gap_ms) return;  // guesses, slowed
  end.rcon_read = true;
  end.rcon_ms = now_ms;
  const std::string line(rcon_line(packet.line));
  const std::string& password = end.config.rcon_password;
  if (password.empty() || packet.word(1) != password) {
    end.rcon_refused++;
    end.rcon_notes.push_back("Bad rcon from " + ge::net::to_string(from) + ": " + line);
    put_text(end, from,
             password.empty() ? "print\nNo rconpassword set on the server.\n"
                              : "print\nBad rconpassword.\n");
    return;
  }
  end.rcon_runs++;
  end.rcon_notes.push_back("Rcon from " + ge::net::to_string(from) + ": " + line);
  end.rcon_asked.push_back({from, line});
}

}  // namespace

void q3_server_rcon_answer(Q3ServerEnd& end, const Address& to, std::string_view text) {
  std::string packet;
  const auto flush = [&] {
    put_text(end, to, "print\n" + packet);
    packet.clear();
  };
  bool sent = false;
  while (!text.empty()) {
    const size_t stop = text.find('\n');
    std::string_view row = text.substr(0, stop == std::string_view::npos ? text.size() : stop + 1);
    text.remove_prefix(row.size());
    if (!packet.empty() && packet.size() + row.size() > kQ3RconPacket) flush(), sent = true;
    for (; row.size() > kQ3RconPacket; row.remove_prefix(kQ3RconPacket)) {  // one line too long
      packet = row.substr(0, kQ3RconPacket);
      flush(), sent = true;
    }
    packet += row;
  }
  if (!packet.empty() || !sent) flush();
}

bool q3_this_machine(const Address& a) {
  if (a.family == ge::net::Family::ipv4) return a.bytes[0] == 127;
  if (a.family != ge::net::Family::ipv6) return false;
  for (int i = 0; i < 15; i++)
    if (a.bytes[i] != 0) return false;
  return a.bytes[15] == 1;
}

void q3_server_receive(Q3ServerEnd& end, const Address& from, std::span<const uint8_t> datagram,
                       int32_t now_ms) {
  if (ge::gen3::is_out_of_band(datagram)) {
    ge::gen3::OobPacket packet;
    if (!ge::gen3::read_oob(datagram, packet)) return;
    // SINGLE PLAYER: a server running the single-player game is nobody else's to find or join;
    // the person on this machine, who started it, plays it.
    const bool single =
        ge::gen3::read_int(ge::gen3::packet_info_value(
            end.game.strings[kQ3CsServerInfo], "g_gametype")) == ge::classic::kQ3GameSinglePlayer;
    const bool hidden = single || end.config.single_player_active;
    if (ge::gen3::same_word(packet.command(), "getchallenge")) {
      if (hidden && !q3_this_machine(from)) return;
      std::string asked(packet.word(1));
      if (!packet.word(2).empty()) asked += " " + std::string(packet.word(2));
      answer_challenge(end, from, asked, now_ms);
    } else if (ge::gen3::same_word(packet.command(), "connect")) {
      answer_connect(end, from, packet.word(1), now_ms);
    } else if (ge::gen3::same_word(packet.command(), "getinfo")) {
      if (!hidden && ge::gen3::browse_draw(end.browse, now_ms))
        put_text(end, from, ge::gen3::info_answer(q3_server_browse_facts(end), packet.word(1)));
    } else if (ge::gen3::same_word(packet.command(), "getstatus")) {
      if (!single && ge::gen3::browse_draw(end.browse, now_ms))
        put_text(end, from, ge::gen3::status_answer(q3_server_browse_facts(end), packet.word(1)));
    } else if (ge::gen3::same_word(packet.command(), "rcon")) {
      take_rcon(end, from, packet, now_ms);
    }
    return;
  }
  uint16_t qport = 0;
  if (!ge::gen3::peek_qport(datagram, qport)) return;
  for (size_t i = 0; i < end.slots.size(); i++) {
    Q3ServerSlot& slot = end.slots[i];
    // By its qport, not its port: a router may move a client to another port mid-game.
    if (slot.state == Q3SlotState::free || !ge::net::same_host(from, slot.address) ||
        slot.channel.qport != qport)
      continue;
    slot.address.port = from.port;
    std::span<const uint8_t> message;
    const ge::gen3::ChannelRead read = ge::gen3::channel_process(slot.channel, datagram, message);
    if (end.config.show_packets)
      note(end, slot,
           "in: " + std::to_string(datagram.size()) + " bytes, message " +
               std::to_string(slot.channel.incoming_sequence) +
               (read == ge::gen3::ChannelRead::piece ? ", a piece" : ""));
    if (end.config.show_drop && read == ge::gen3::ChannelRead::stale)
      note(end, slot,
           "sent a message out of its order, after " +
               std::to_string(slot.channel.incoming_sequence) + ": dropped");
    if (end.config.show_drop && read == ge::gen3::ChannelRead::message && slot.channel.dropped > 0)
      note(end, slot,
           "lost " + std::to_string(slot.channel.dropped) + " before message " +
               std::to_string(slot.channel.incoming_sequence));
    if (read != ge::gen3::ChannelRead::message) return;
    slot.bytes_in += datagram.size();
    // A zombie's channel is kept in step; what it says is not read.
    if (slot.state == Q3SlotState::zombie) return;
    slot.last_packet_ms = now_ms;
    uint8_t plain[ge::gen3::kMaxMessage];
    if (message.size() > sizeof plain) return;
    std::memcpy(plain, message.data(), message.size());
    ge::gen3::mask_client_message({plain, message.size()}, slot.challenge, slot.commands);
    take_message(end, int(i), {plain, message.size()}, now_ms);
    return;
  }
  // A channel's datagram from nobody we know: tell it there is no connection.
  end.strangers++;
  put_text(end, from, "disconnect");
}

void q3_server_frame(Q3ServerEnd& end, int32_t now_ms) {
  end.now_ms = now_ms;
  for (size_t i = 0; i < end.slots.size(); i++) {
    Q3ServerSlot& slot = end.slots[i];
    if (slot.state == Q3SlotState::free) continue;
    if (slot.last_packet_ms > now_ms) slot.last_packet_ms = now_ms;
    if (slot.state == Q3SlotState::zombie) {
      if (slot.last_packet_ms < now_ms - end.config.zombie_ms) {
        slot = Q3ServerSlot{};
        continue;
      }
    } else if (slot.last_packet_ms < now_ms - end.config.timeout_ms) {
      q3_server_drop(end, int(i), "timed out");
      slot = Q3ServerSlot{};
      continue;
    }
    if (slot.channel.sending_pieces) {
      if (now_ms < slot.next_piece_ms) continue;
      slot.next_piece_ms =
          now_ms + rate_ms(end, slot, slot.channel.unsent.size() - slot.channel.unsent_at);
      next_piece(end, slot);
      continue;
    }
    if (now_ms >= slot.next_snapshot_ms && slot.state != Q3SlotState::active)
      send_snapshot(end, int(i), nullptr, now_ms);
  }
}

bool q3_server_snapshot_due(const Q3ServerEnd& end, int slot, int32_t now_ms) {
  if (slot < 0 || size_t(slot) >= end.slots.size()) return false;
  const Q3ServerSlot& s = end.slots[size_t(slot)];
  return s.state == Q3SlotState::active && !s.channel.sending_pieces &&
         now_ms >= s.next_snapshot_ms;
}

void q3_server_snapshot(Q3ServerEnd& end, int slot, const Q3SnapshotOut& snap, int32_t now_ms) {
  if (slot < 0 || size_t(slot) >= end.slots.size() || !snap.player) return;
  const Q3ServerSlot& s = end.slots[size_t(slot)];
  if (s.state != Q3SlotState::active || s.channel.sending_pieces) return;
  send_snapshot(end, slot, &snap, now_ms);
}

void q3_server_command(Q3ServerEnd& end, int slot, std::string_view text) {
  if (slot >= 0) {
    if (size_t(slot) < end.slots.size() && end.slots[size_t(slot)].state != Q3SlotState::free)
      add_command(end, slot, text);
    return;
  }
  for (size_t i = 0; i < end.slots.size(); i++)
    if (end.slots[i].state >= Q3SlotState::primed) add_command(end, int(i), text);
}

void q3_server_set_string(Q3ServerEnd& end, int index, std::string_view value, uint64_t not_to) {
  if (index < 0 || index >= ge::gen3::kConfigStrings) return;
  std::string& held = end.game.strings[size_t(index)];
  if (held == value) return;
  held = std::string(value);
  const std::string number = std::to_string(index);
  const auto tell = [&](std::string_view word, std::string_view part) {
    std::string text(word);
    text += ' ';
    text += number;
    text += " \"";
    text += part;
    text += "\"\n";
    if (not_to == 0) {
      q3_server_command(end, -1, text);
      return;
    }
    for (size_t i = 0; i < end.slots.size(); i++)
      if (end.slots[i].state >= Q3SlotState::primed && (i >= 64 || !((not_to >> i) & 1)))
        q3_server_command(end, int(i), text);
  };
  if (value.size() < kStringPiece) {
    tell("cs", value);
    return;
  }
  // A long one in pieces: the first, the middle ones, the last.
  const size_t step = kStringPiece - 1;
  for (size_t sent = 0; sent < value.size(); sent += step) {
    const size_t remaining = value.size() - sent;
    tell(sent == 0 ? "bcs0" : remaining < kStringPiece ? "bcs2" : "bcs1", value.substr(sent, step));
  }
}

void q3_server_drop(Q3ServerEnd& end, int index, std::string_view reason) {
  if (index < 0 || size_t(index) >= end.slots.size()) return;
  Q3ServerSlot& slot = end.slots[size_t(index)];
  if (slot.state == Q3SlotState::free || slot.state == Q3SlotState::zombie) return;
  // Its address may ask for a challenge again.
  for (Q3ServerEnd::Challenge& c : end.challenges)
    if (c.ms >= 0 && c.address == slot.address) {
      c.connected = false;
      break;
    }
  std::string told = "print \"";
  told += slot.name;
  told += "^7 ";
  told += reason;
  told += "\n\"";
  q3_server_command(end, -1, told);
  slot.state = Q3SlotState::zombie;
  event(end, Q3ServerEvent::Kind::dropped, index, std::string(reason));
  std::string last = "disconnect \"";
  last += reason;
  last += '"';
  add_command(end, index, last);
}

}  // namespace shooters_edge::net
