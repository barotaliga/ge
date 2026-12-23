// The server end's working, for a game's records (server_end.hpp): connectionless packets
// answered, slots taken and freed, messages built (the acknowledged command, the commands still
// owed, a game state or a snapshot) and sent through each slot's channel, a client's messages
// read into events. A game includes this in one file and instantiates the templates there.
//
// ge:summary The server end's working: the handshake, slots, messages out, client messages in
// ge:keywords server-end handshake challenge connect gamestate snapshot delta-base reliable
// ge:keywords usercmd rate zombie timeout config-string instantiate
// ge:skill gen3 net
// ge:test tests/gen3_server_end_test.cpp
#pragma once

#include <algorithm>
#include <cstring>

#include "gen3/client_message.hpp"
#include "gen3/oob.hpp"
#include "gen3/server_end.hpp"
#include "gen3/text.hpp"

namespace ge::gen3 {

namespace server_end_detail {

inline constexpr int32_t kIdleSnapshotMs =
    1000;  // between the empty snapshots of a client not active
inline constexpr size_t kRateHeaderBytes = 48;  // what a datagram costs a rate beside its bytes
inline constexpr size_t kRateMostBytes = 1500;
inline constexpr size_t kStringPiece = kMaxString - 24;  // a long config string's piece, its end in
// Between the pieces of a game state sent again on a line without a pace: wider than such a line
// is likely to swap, and the time between two of the usual server's frames.
inline constexpr int32_t kPieceGapMs = 50;
// A client still naming the old level this long after its game state went out is sent it again.
inline constexpr int32_t kGameStateAgainMs = 2000;

template <class G>
bool unpaced(const ServerEnd<G>& end, const ServerSlot<G>& slot) {
  return end.config.lan_force_rate && on_own_network(slot.address);
}

// Whether a pack going down to `slot` has a ceiling of its own.
template <class G>
bool by_download_rate(const ServerEnd<G>& end, const ServerSlot<G>& slot) {
  return end.config.download_rate > 0 && !slot.sending.name.empty();
}

template <class G>
int32_t rate_ms(const ServerEnd<G>& end, const ServerSlot<G>& slot, size_t bytes) {
  if (unpaced(end, slot)) return 0;
  int32_t rate = slot.rate;
  const int32_t most = by_download_rate(end, slot) ? end.config.download_rate : end.config.max_rate;
  if (most > 0) rate = std::min(rate, std::max(1000, most));
  return int32_t((std::min(bytes, kRateMostBytes) + kRateHeaderBytes) * 1000 / size_t(rate));
}

// Whether the message going out in pieces is a game state sent again, its pieces spaced.
template <class G>
bool spaced_pieces(const ServerSlot<G>& slot) {
  return slot.swaps_pieces && slot.channel.outgoing_sequence == slot.game_state_message;
}

// How long the rest of a message going out in pieces waits for its next one.
template <class G>
int32_t piece_wait(const ServerEnd<G>& end, const ServerSlot<G>& slot) {
  const int32_t paced = rate_ms(end, slot, slot.channel.unsent.size() - slot.channel.unsent_at);
  return spaced_pieces(slot) ? std::max(paced, kPieceGapMs) : paced;
}

// A line about a client's channel for the server's console; a console nobody reads is not let
// grow without end.
template <class G>
void note(ServerEnd<G>& end, const ServerSlot<G>& slot, const std::string& what) {
  if (end.channel_notes.size() < 512)
    end.channel_notes.push_back(ge::net::to_string(slot.address) + " " + what);
}

// A line for the server's own console; an owner that never reads them keeps the newest few.
template <class G>
void tell_console(ServerEnd<G>& end, std::string line) {
  constexpr size_t kMostNotes = 256;
  if (end.notes.size() >= kMostNotes) end.notes.erase(end.notes.begin());
  end.notes.push_back(std::move(line));
}

template <class G>
void put(ServerEnd<G>& end, ServerSlot<G>& slot, std::span<const uint8_t> datagram) {
  slot.bytes_out += datagram.size();
  if (end.config.show_packets)
    note(
        end, slot,
        "out: " + std::to_string(datagram.size()) + " bytes, message " +
            std::to_string(slot.channel.outgoing_sequence - (slot.channel.sending_pieces ? 0 : 1)) +
            (slot.channel.sending_pieces ? ", a piece" : ""));
  end.send(slot.address, datagram);
}

template <class G>
void put_text(ServerEnd<G>& end, const ge::net::Address& to, std::string_view text) {
  const std::vector<uint8_t> packet = oob_text(text);
  end.send(to, packet);
}

// The sequence the next message handed to `transmit` will have.
template <class G>
int32_t next_sequence(const ServerSlot<G>& slot) {
  return slot.channel.outgoing_sequence +
         (slot.channel.sending_pieces ? 1 + int32_t(slot.waiting.size()) : 0);
}

// A message masked for the sequence it gets and put on the channel.
template <class G>
void transmit_now(ServerEnd<G>& end, ServerSlot<G>& slot, std::vector<uint8_t>& message) {
  mask_server_message(message, slot.challenge, slot.channel.outgoing_sequence,
                      slot.client_command_text);
  uint8_t out[kMaxPacket];
  const size_t n = channel_transmit(slot.channel, message, out);
  if (n) put(end, slot, {out, n});
}

template <class G>
void next_piece(ServerEnd<G>& end, ServerSlot<G>& slot) {
  uint8_t out[kMaxPacket];
  const size_t n = channel_next_piece(slot.channel, out);
  if (n) put(end, slot, {out, n});
  if (!slot.channel.sending_pieces && !slot.waiting.empty()) {
    std::vector<uint8_t> message = std::move(slot.waiting.front());
    slot.waiting.pop_front();
    transmit_now(end, slot, message);
  }
}

// A finished message on its way (behind the pieces still going out, if any), and the slot's
// next snapshot paced by it.
template <class G>
void transmit(ServerEnd<G>& end, ServerSlot<G>& slot, std::span<const uint8_t> message,
              int32_t now_ms) {
  SentFrame<typename G::Records>& frame =
      slot.frames[size_t(next_sequence(slot) & (kSnapshotBackup - 1))];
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
  if (unpaced(end, slot))
    wait = 0;
  else if (!slot.rate_delayed && !by_download_rate(end, slot))
    wait = slot.snapshot_ms;
  // A loading client's empty snapshots come a second apart, unless a pack rides them.
  if (slot.state != SlotState::active && slot.sending.name.empty())
    wait = std::max(wait, kIdleSnapshotMs);
  slot.next_snapshot_ms = now_ms + wait;
  // A message going out in pieces: the rest are paced by the rate alone, not by the second
  // between a loading client's empty snapshots.
  if (slot.channel.sending_pieces) slot.next_piece_ms = now_ms + piece_wait(end, slot);
}

// What every message starts with: the last client command taken, the commands still owed.
template <class G>
void begin_message(BitWriter& w, ServerSlot<G>& slot) {
  w.write_long(slot.client_command);
  for (int32_t c = slot.command_acknowledged + 1; c <= slot.command_sequence; c++) {
    write_server_command(w, c,
                         slot.commands[size_t(c & (kReliableCommandsOf<typename G::Records> - 1))]);
    slot.command_sends++;
  }
}

template <class G>
void add_command(ServerEnd<G>& end, int index, std::string_view text) {
  ServerSlot<G>& slot = end.slots[size_t(index)];
  slot.command_sequence++;
  // One past what the ring holds unacknowledged (exactly: the drop's own words then pass).
  if (slot.command_sequence - slot.command_acknowledged ==
      kReliableCommandsOf<typename G::Records> + 1) {
    server_drop(end, index, "Server command overflow");
    return;
  }
  slot.commands[size_t(slot.command_sequence & (kReliableCommandsOf<typename G::Records> - 1))] =
      wire_text(text);
}

template <class G>
void send_game_state(ServerEnd<G>& end, int index, int32_t now_ms) {
  ServerSlot<G>& slot = end.slots[size_t(index)];
  slot.state = SlotState::primed;
  slot.pure_claimed = slot.pure_proved = false;
  slot.game_state_message = next_sequence(slot);
  slot.game_state_ms = now_ms;
  slot.game_state_level = end.server_id;
  std::vector<uint8_t> buffer(kMessageBytesOf<typename G::Records>);
  BitWriter w{buffer};
  begin_message(w, slot);
  end.game.command_sequence = slot.command_sequence;
  end.game.client = index;
  write_game_state(w, end.game);
  w.write_byte(kSvcEnd);
  if (w.overflowed) {
    server_drop(end, index, "The level's game state does not fit a message");
    return;
  }
  slot.game_states++;
  transmit(end, slot, {buffer.data(), w.size()}, now_ms);
}

// A snapshot message to `slot`: `snap`, or the empty one of a client not active.
template <class G>
void send_snapshot(ServerEnd<G>& end, int index, const SnapshotOut<typename G::Records>* snap,
                   int32_t now_ms) {
  ServerSlot<G>& slot = end.slots[size_t(index)];
  const int32_t sequence = next_sequence(slot);
  SentFrame<typename G::Records>& frame = slot.frames[size_t(sequence & (kSnapshotBackup - 1))];
  frame.player = snap ? *snap->player : typename G::Records::Player{};
  frame.area_bytes = snap ? uint8_t(std::min(snap->areas.size(), size_t(kAreaBytes))) : 0;
  if (frame.area_bytes) std::memcpy(frame.areas, snap->areas.data(), frame.area_bytes);
  frame.entities.clear();
  if (snap) {
    const size_t count = std::min(snap->entities.size(), size_t(kSnapshotEntities));
    frame.entities.assign(snap->entities.begin(), snap->entities.begin() + ptrdiff_t(count));
  }
  frame.entities_before = slot.entities_sent;
  slot.entities_sent += int64_t(frame.entities.size());

  // The base: the snapshot the client acknowledged, while both ends still hold it.
  const SentFrame<typename G::Records>* base = nullptr;
  int back = 0;
  if (slot.state == SlotState::active && slot.delta_message > 0 &&
      sequence - slot.delta_message < kSnapshotBackup - 3) {
    const SentFrame<typename G::Records>& old =
        slot.frames[size_t(slot.delta_message & (kSnapshotBackup - 1))];
    if (frame.entities_before - old.entities_before <= kStreamEntities - 128) {
      base = &old;
      back = sequence - slot.delta_message;
    }
  }
  SnapshotOut<typename G::Records> to;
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
  to.flags = uint8_t(end.snapshot_bit | (slot.rate_delayed ? kSnapRateDelayed : 0) |
                     (slot.state != SlotState::active && !slot.dropped_early ? kSnapNotActive : 0));
  to.areas = {frame.areas, frame.area_bytes};
  to.player = &frame.player;
  to.entities = frame.entities;
  SnapshotOut<typename G::Records> from;
  if (base) {
    from.areas = {base->areas, base->area_bytes};
    from.player = &base->player;
    from.entities = base->entities;
  }

  // The whole message; without its snapshot when that does not fit; bare when even the commands
  // owed do not (they then stay owed).
  uint8_t buffer[kMessageBytesOf<typename G::Records>];
  BitWriter w{buffer};
  for (int attempt = 0; attempt < 3; attempt++) {
    w = BitWriter{buffer};
    if (attempt < 2)
      begin_message(w, slot);
    else
      w.write_long(slot.client_command);
    if (attempt == 0) write_snapshot(w, to, base ? &from : nullptr, back, end.game.baselines);
    // A pack going down rides the whole message alone; its state moves only when that fits.
    Sending going = slot.sending;
    if (attempt == 0) send_write(w, going, send_budget(slot.rate, slot.snapshot_ms), now_ms);
    for (int32_t pad = 0; attempt == 0 && pad < end.config.pad_packets; pad++)
      w.write_byte(kSvcNop);
    w.write_byte(kSvcEnd);
    if (!w.overflowed) {
      if (attempt == 0) slot.sending = going;
      break;
    }
  }
  if (snap) (base ? slot.snapshots_delta : slot.snapshots_whole)++;
  transmit(end, slot, {buffer, w.size()}, now_ms);
}

// A number a client's info names under `key`, held to [low, high]; `unset` when it names none.
inline int32_t info_number(const std::string& info, std::string_view key, int32_t unset,
                           int32_t low, int32_t high) {
  const std::string text = packet_info_value(info, key);
  return text.empty() ? unset : std::clamp(packet_number(text), low, high);
}

// What the end itself reads of a client's info, and the two keys it keeps honest: where the
// client is, and a handicap that is a percentage.
template <class G>
void apply_info(ServerSlot<G>& slot) {
  std::string& info = slot.info;
  if (packet_info_value(info, "ip").empty())
    packet_info_set(info, "ip", ge::net::to_string(slot.address));
  if (const std::string given = packet_info_value(info, "handicap"); !given.empty()) {
    const bool a_percentage = given.size() <= 4 && info_number(info, "handicap", 0, 0, 101) >= 1 &&
                              info_number(info, "handicap", 0, 0, 101) <= 100;
    if (!a_percentage) packet_info_set(info, "handicap", "100");
  }
  slot.snapshot_ms = 1000 / info_number(info, "snaps", 20, 1, 30);
  slot.rate = info_number(info, "rate", 3000, 1000, 90000);
  slot.name = packet_info_value(info, "name");
}

template <class G>
void event(ServerEnd<G>& end, EventKind kind, int slot, std::string text = {},
           const typename G::Command& move = {}) {
  if (kind == EventKind::dropped && end.on_gone) end.on_gone(slot);
  end.events.push_back({kind, slot, std::move(text), move});
}

template <class G>
bool same_client(const ServerSlot<G>& slot, const ge::net::Address& from, uint16_t qport) {
  return slot.state != SlotState::free && ge::net::same_host(from, slot.address) &&
         (slot.channel.qport == qport || from.port == slot.address.port);
}

template <class G>
void answer_challenge(ServerEnd<G>& end, const ge::net::Address& from, std::string_view asked,
                      int32_t now_ms) {
  // The one this address holds and has not used, or the oldest's place.
  size_t at = end.challenges.size(), oldest = 0;
  for (size_t i = 0; i < end.challenges.size(); i++) {
    const ServerChallenge& c = end.challenges[i];
    if (c.ms >= 0 && !c.connected && c.address == from) {
      at = i;
      break;
    }
    if (c.ms < end.challenges[oldest].ms) oldest = i;
  }
  if (at == end.challenges.size()) {
    at = oldest;
    ServerChallenge& c = end.challenges[at];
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

template <class G>
void refuse(ServerEnd<G>& end, const ge::net::Address& from, std::string_view why) {
  end.refused++;
  std::string text = "print\n";
  text += why;
  text += '\n';
  put_text(end, from, text);
}

template <class G>
void answer_connect(ServerEnd<G>& end, const ge::net::Address& from, std::string_view sent_info,
                    int32_t now_ms) {
  std::string info(sent_info.substr(0, kInfoChars - 1));
  if (packet_number(packet_info_value(info, "protocol")) != G::kProtocol) {
    refuse(end, from, "Server uses protocol version " + std::to_string(G::kProtocol) + ".");
    return;
  }
  const int32_t challenge = packet_number(packet_info_value(info, "challenge"));
  const uint16_t qport = uint16_t(packet_number(packet_info_value(info, "qport")));
  int index = -1;
  for (size_t i = 0; i < end.slots.size() && index < 0; i++)
    if (same_client(end.slots[i], from, qport)) index = int(i);
  if (index >= 0) {
    ServerSlot<G>& held = end.slots[size_t(index)];
    // The connect we took, sent again because nothing of ours reached the client: the answer
    // once more, the place as it is.
    if (held.challenge == challenge && held.messages_in == 0 &&
        (held.state == SlotState::connected || held.state == SlotState::primed)) {
      put_text(end, from, "connectResponse");
      return;
    }
    // The same client again too soon: left unanswered.
    if (now_ms - held.connected_ms < end.config.reconnect_ms) return;
  }

  ServerChallenge* held = nullptr;
  for (ServerChallenge& c : end.challenges)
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
  packet_info_set(info, "ip", ge::net::to_string(from));
  held->connected = true;

  // The reserved slots come first, and only the private password is seated in them.
  const bool invited = !end.config.private_password.empty() &&
                       packet_info_value(info, "password") == end.config.private_password;
  const size_t first = invited ? 0 : size_t(std::clamp(end.config.private_clients, 0, 64));
  for (size_t i = first; i < end.slots.size() && index < 0; i++)
    if (end.slots[i].state == SlotState::free && ((end.bots >> i) & 1u) == 0) index = int(i);
  if (index < 0 && this_machine(from)) {
    // The window's own player is never left out by bots: with every seat past the reserved ones a
    // bot's, the last one goes; with a person in any of them, the player is told why.
    size_t bots = 0;
    for (size_t i = first; i < end.slots.size(); i++)
      bots += end.slots[i].state == SlotState::free && ((end.bots >> i) & 1u) != 0 ? 1 : 0;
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
  ServerSlot<G>& slot = end.slots[size_t(index)];
  // A client that connects again starts over; the game hears the old one leave first.
  if (slot.state >= SlotState::connected) {
    tell_console(end, ge::net::to_string(from) + " connects again.");
    event(end, EventKind::dropped, index, "connected again");
  }
  slot = ServerSlot<G>{};
  slot.address = from;
  slot.challenge = challenge;
  slot.channel.qport = qport;
  slot.info = std::move(info);
  if (end.admit) {
    const std::string why = end.admit(index, slot.info);
    if (!why.empty()) {
      refuse(end, from, why);
      slot = ServerSlot<G>{};
      return;
    }
  }
  apply_info(slot);
  slot.state = SlotState::connected;
  slot.next_snapshot_ms = slot.last_packet_ms = slot.connected_ms = now_ms;
  end.connects++;
  tell_console(end, "Client " + std::to_string(index) + " connecting, its challenge answered in " +
                        std::to_string(now_ms - held->ms) + " ms.");
  put_text(end, from, "connectResponse");
  event(end, EventKind::connected, index, slot.info);
}

// One client command off the message. False when the message's rest is not to be read.
// A client's proof of its packs, on a pure server.
template <class G>
void take_claim(ServerEnd<G>& end, int index, const std::vector<std::string>& words) {
  if (!end.packs.pure) return;
  ServerSlot<G>& slot = end.slots[size_t(index)];
  const Purity purity = pure_judge(end.packs, end.game.checksum_feed, end.proof_level_id, words);
  if (purity == Purity::stale) return;
  slot.pure_claimed = true;
  slot.pure_proved = purity == Purity::pure;
  if (slot.pure_proved) return;
  end.unpure++;
  server_drop(end, index,
              "This server checks game files, and yours differ from its own. Put the game's own "
              "pk3 files back, or let the game download the server's.");
}

// A client asks for the pack `name` ("baseq3/arena.pk3"): it goes, or the next message says
// why not.
template <class G>
void start_sending(ServerEnd<G>& end, ServerSlot<G>& slot, const std::string& name) {
  slot.sending = Sending{};
  slot.sending.name = name;
  const std::string bare = name.size() > 4 ? name.substr(0, name.size() - 4) : name;
  if (G::stock_pack(bare)) {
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

template <class G>
bool take_command(ServerEnd<G>& end, int index, BitReader& r, int32_t now_ms) {
  ServerSlot<G>& slot = end.slots[size_t(index)];
  int32_t sequence = 0;
  std::string text;
  read_client_command(r, sequence, text);
  if (slot.client_command >= sequence) return true;  // a repeat
  if (sequence > slot.client_command + 1) {
    server_drop(end, index, "Lost reliable commands");
    return false;
  }
  std::vector<std::string> words;
  line_words(text, words);
  const std::string_view word = words.empty() ? std::string_view() : words[0];
  const WordPace& pace = end.config.words;
  const bool free = std::any_of(pace.free.begin(), pace.free.end(),
                                [&](const std::string& f) { return same_text(f, word); });
  const bool flooding = !free && end.config.flood_protect && slot.state == SlotState::active &&
                        now_ms < slot.next_command_ms;
  if (!free || pace.free_starts_wait) slot.next_command_ms = now_ms + pace.gap_ms;

  if (word == "userinfo") {
    slot.info = words.size() > 1 ? words[1].substr(0, kInfoChars - 1) : std::string();
    apply_info(slot);
    event(end, EventKind::info_changed, index, slot.info);
  } else if (word == "disconnect") {
    server_drop(end, index, "disconnected");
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
    const SendAck ack = send_ack(slot.sending, words.size() > 1 ? read_int(words[1]) : -1, now_ms);
    if (ack == SendAck::done) {
      end.packs_sent++;
      tell_console(end, "Client " + std::to_string(index) + " has \"" + slot.sending.name + "\".");
    }
    if (ack == SendAck::broken) server_drop(end, index, "The download lost its place");
  } else if (word == "stopdl") {
    slot.sending = Sending{};
  } else if (!flooding) {
    event(end, EventKind::command, index, text);
  }
  slot.client_command = sequence;
  slot.client_command_text = std::move(text);
  return true;
}

template <class G>
void take_moves(ServerEnd<G>& end, int index, BitReader& r, bool delta, int32_t now_ms) {
  ServerSlot<G>& slot = end.slots[size_t(index)];
  slot.delta_message = delta ? slot.message_acknowledged : -1;
  typename G::Command moves[kMovesAMessage];
  const uint32_t key =
      move_key(end.game.checksum_feed, slot.message_acknowledged,
               slot.commands[size_t(slot.command_acknowledged &
                                    (kReliableCommandsOf<typename G::Records> - 1))]);
  const int count =
      read_client_moves(r, key, std::span<typename G::Command>(moves), G::read_command_keyed);
  if (count == 0) {
    end.damaged++;
    return;
  }
  // A snapshot's time to its client is the time to the FIRST packet that acknowledges it: the
  // packets after it, until the next snapshot lands, name the same one.
  if (SentFrame<typename G::Records>& told =
          slot.frames[size_t(slot.message_acknowledged & (kSnapshotBackup - 1))];
      told.acknowledged_ms < 0)
    told.acknowledged_ms = now_ms;
  // A pure server lets nobody in before the proof: a game state's answer may be lost with the
  // proof in it, and an active client that never claimed is told the level again.
  if (end.packs.pure && !slot.pure_claimed) {
    if (slot.state == SlotState::active) send_game_state(end, index, now_ms);
    return;
  }
  // The first move after a game state puts the client in the game. One later than the newest was
  // made on the level before, whose clock ran ahead of this one's.
  if (slot.state == SlotState::primed) {
    slot.state = SlotState::active;
    slot.delta_message = -1;
    slot.next_snapshot_ms = now_ms;
    const typename G::Command& first =
        *std::find_if(moves, moves + count, [&](const typename G::Command& m) {
          return m.server_time <= moves[count - 1].server_time;
        });
    slot.last_move = first;
    event(end, EventKind::began, index, {}, first);
  }
  if (slot.state != SlotState::active) {
    slot.delta_message = -1;
    return;
  }
  for (int i = 0; i < count; i++) {
    // From before a restart, or one already run (a client sends its last few again).
    if (moves[i].server_time > moves[count - 1].server_time) continue;
    if (moves[i].server_time <= slot.last_move.server_time) continue;
    slot.last_move = moves[i];
    slot.moves_in++;
    event(end, EventKind::move, index, {}, moves[i]);
  }
}

template <class G>
void take_message(ServerEnd<G>& end, int index, std::span<const uint8_t> message, int32_t now_ms) {
  ServerSlot<G>& slot = end.slots[size_t(index)];
  slot.messages_in++;
  BitReader r{message};
  ClientHead head;
  read_client_head(r, head);
  slot.message_acknowledged = head.message_acknowledged;
  if (head.message_acknowledged < 0) return;
  slot.command_acknowledged = head.command_acknowledged;
  // Numbers no client of ours could mean: left unanswered, and nothing is owed again for them.
  if (slot.command_acknowledged <
      slot.command_sequence - kReliableCommandsOf<typename G::Records>) {
    slot.command_acknowledged = slot.command_sequence;
    return;
  }
  if (head.server_id != end.server_id) {
    // Written before the restart reached the client: let it pass.
    if (head.server_id >= end.restarted_server_id && head.server_id < end.server_id) return;
    // It has messages past the game state we sent, and still does not know the level; or it
    // has heard nothing since, and what it would acknowledge may be lost with the rest.
    if (head.message_acknowledged > slot.game_state_message ||
        (!slot.channel.sending_pieces && now_ms - slot.game_state_ms >= kGameStateAgainMs)) {
      // It was lost on a line without a pace: the next goes with its pieces spaced.
      if (slot.game_state_level == end.server_id && unpaced(end, slot)) slot.swaps_pieces = true;
      send_game_state(end, index, now_ms);
    }
    return;
  }
  int op = read_client_op(r);
  for (; op == kClcCommand; op = read_client_op(r)) {
    if (!take_command(end, index, r, now_ms)) return;
    if (slot.state == SlotState::zombie) return;
  }
  if (op == kClcMove || op == kClcMoveNoDelta)
    take_moves(end, index, r, op == kClcMove, now_ms);
  else if (op != kClcEnd)
    end.damaged++;
}

}  // namespace server_end_detail

template <class G>
void server_start(ServerEnd<G>& end, const ServerConfig& config, Send send) {
  end = ServerEnd<G>{};
  end.config = config;
  end.config.max_clients = std::clamp(config.max_clients, 1, G::kMaxClients);
  end.send = std::move(send);
  end.slots.resize(size_t(end.config.max_clients));
  end.challenges.resize(size_t(kChallenges));
  end.rng = ge::core::make_rng(config.seed);
}

template <class G>
bool server_set_seats(ServerEnd<G>& end, int seats, std::string& error) {
  seats = std::clamp(seats, 1, G::kMaxClients);
  for (size_t n = size_t(seats); n < end.slots.size(); n++)
    if (end.slots[n].state != SlotState::free) {
      error = "a player sits in a seat past " + std::to_string(seats) +
              ": the seats stay until they leave";
      return false;
    }
  end.slots.resize(size_t(seats));
  end.config.max_clients = seats;
  end.config.private_clients = std::min(end.config.private_clients, seats);
  return true;
}

template <class G>
void server_level(ServerEnd<G>& end, int32_t server_id) {
  end.server_id = end.restarted_server_id = server_id;
  end.snapshot_bit ^= kSnapServerCount;
  // A pure level's proofs are folded with a number no client saw before.
  end.proof_level_id = server_id;
  if (end.packs.pure)
    end.game.checksum_feed = int32_t(uint32_t(ge::core::next(end.rng) * 4294967295.0) | 1u);
  for (ServerSlot<G>& slot : end.slots)
    if (slot.state >= SlotState::connected) {
      slot.state = SlotState::connected;
      slot.game_time_known = false;  // a new level's clock is its own
    }
}

template <class G>
void server_restart(ServerEnd<G>& end, int32_t server_id) {
  end.restarted_server_id = end.server_id;
  end.server_id = server_id;
  end.snapshot_bit ^= kSnapServerCount;
}

template <class G>
BrowseFacts server_browse_facts(const ServerEnd<G>& end) {
  BrowseFacts facts;
  facts.protocol = G::kProtocol;
  facts.more = end.config.info_more;
  facts.server_info = end.game.strings[kCsServerInfo];
  facts.host_name = packet_info_value(facts.server_info, "sv_hostname");
  facts.map = packet_info_value(facts.server_info, "mapname");
  facts.max_clients = std::max(end.config.max_clients - std::max(end.config.private_clients, 0), 0);
  facts.game_type = read_int(packet_info_value(facts.server_info, "g_gametype"));
  facts.pure = end.pure;
  facts.game_folder = end.game_folder;
  facts.min_ping = end.config.min_ping;
  facts.max_ping = end.config.max_ping;
  for (size_t n = 0; n < end.slots.size(); n++) {
    const ServerSlot<G>& slot = end.slots[n];
    const bool bot = n < 64 && ((end.bots >> n) & 1U) != 0;
    if (slot.state >= SlotState::connected || bot)
      facts.players.push_back({slot.score, slot.ping, slot.name});
  }
  return facts;
}

namespace server_end_detail {

// What follows the password in an `rcon` packet's line, as written: the line the console runs.
inline std::string_view rcon_line(std::string_view text) {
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

template <class G>
void take_rcon(ServerEnd<G>& end, const ge::net::Address& from, const OobPacket& packet,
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

}  // namespace server_end_detail

template <class G>
void server_rcon_answer(ServerEnd<G>& end, const ge::net::Address& to, std::string_view text) {
  std::string packet;
  const auto flush = [&] {
    server_end_detail::put_text(end, to, "print\n" + packet);
    packet.clear();
  };
  bool sent = false;
  while (!text.empty()) {
    const size_t stop = text.find('\n');
    std::string_view row = text.substr(0, stop == std::string_view::npos ? text.size() : stop + 1);
    text.remove_prefix(row.size());
    if (!packet.empty() && packet.size() + row.size() > kRconPacket) flush(), sent = true;
    for (; row.size() > kRconPacket; row.remove_prefix(kRconPacket)) {  // one line too long
      packet = row.substr(0, kRconPacket);
      flush(), sent = true;
    }
    packet += row;
  }
  if (!packet.empty() || !sent) flush();
}

template <class G>
void server_receive(ServerEnd<G>& end, const ge::net::Address& from,
                    std::span<const uint8_t> datagram, int32_t now_ms) {
  if (is_out_of_band(datagram)) {
    OobPacket packet;
    if (!read_oob(datagram, packet, connect_packed<G>())) return;
    // SINGLE PLAYER: a server running the single-player game is nobody else's to find or join;
    // the person on this machine, who started it, plays it.
    const bool single = read_int(packet_info_value(end.game.strings[kCsServerInfo],
                                                   "g_gametype")) == G::kSinglePlayerGame;
    const bool hidden = single || end.config.single_player_active;
    if (same_word(packet.command(), "getchallenge")) {
      if (hidden && !this_machine(from)) return;
      std::string asked(packet.word(1));
      if (!packet.word(2).empty()) asked += " " + std::string(packet.word(2));
      server_end_detail::answer_challenge(end, from, asked, now_ms);
    } else if (same_word(packet.command(), "connect")) {
      server_end_detail::answer_connect(end, from, packet.word(1), now_ms);
    } else if (same_word(packet.command(), "getinfo")) {
      if (!hidden && browse_draw(end.browse, now_ms))
        server_end_detail::put_text(end, from,
                                    info_answer(server_browse_facts(end), packet.word(1)));
    } else if (same_word(packet.command(), "getstatus")) {
      if (!single && browse_draw(end.browse, now_ms))
        server_end_detail::put_text(end, from,
                                    status_answer(server_browse_facts(end), packet.word(1)));
    } else if (same_word(packet.command(), "rcon")) {
      server_end_detail::take_rcon(end, from, packet, now_ms);
    }
    return;
  }
  uint16_t qport = 0;
  if (!peek_qport(datagram, qport)) return;
  for (size_t i = 0; i < end.slots.size(); i++) {
    ServerSlot<G>& slot = end.slots[i];
    // By its qport, not its port: a router may move a client to another port mid-game.
    if (slot.state == SlotState::free || !ge::net::same_host(from, slot.address) ||
        slot.channel.qport != qport)
      continue;
    slot.address.port = from.port;
    std::span<const uint8_t> message;
    const ChannelRead read = channel_process(slot.channel, datagram, message);
    if (end.config.show_packets)
      server_end_detail::note(end, slot,
                              "in: " + std::to_string(datagram.size()) + " bytes, message " +
                                  std::to_string(slot.channel.incoming_sequence) +
                                  (read == ChannelRead::piece ? ", a piece" : ""));
    if (end.config.show_drop && read == ChannelRead::stale)
      server_end_detail::note(end, slot,
                              "sent a message out of its order, after " +
                                  std::to_string(slot.channel.incoming_sequence) + ": dropped");
    if (end.config.show_drop && read == ChannelRead::message && slot.channel.dropped > 0)
      server_end_detail::note(end, slot,
                              "lost " + std::to_string(slot.channel.dropped) + " before message " +
                                  std::to_string(slot.channel.incoming_sequence));
    if (read != ChannelRead::message) return;
    slot.bytes_in += datagram.size();
    // A zombie's channel is kept in step; what it says is not read.
    if (slot.state == SlotState::zombie) return;
    slot.last_packet_ms = now_ms;
    uint8_t plain[kMessageBytesOf<typename G::Records>];
    if (message.size() > sizeof plain) return;
    std::memcpy(plain, message.data(), message.size());
    mask_client_message({plain, message.size()}, slot.challenge, slot.commands);
    server_end_detail::take_message(end, int(i), {plain, message.size()}, now_ms);
    return;
  }
  // A channel's datagram from nobody we know: tell it there is no connection.
  end.strangers++;
  server_end_detail::put_text(end, from, "disconnect");
}

template <class G>
void server_frame(ServerEnd<G>& end, int32_t now_ms) {
  end.now_ms = now_ms;
  for (size_t i = 0; i < end.slots.size(); i++) {
    ServerSlot<G>& slot = end.slots[i];
    if (slot.state == SlotState::free) continue;
    if (slot.last_packet_ms > now_ms) slot.last_packet_ms = now_ms;
    if (slot.state == SlotState::zombie) {
      if (slot.last_packet_ms < now_ms - end.config.zombie_ms) {
        slot = ServerSlot<G>{};
        continue;
      }
    } else if (slot.last_packet_ms < now_ms - end.config.timeout_ms) {
      server_drop(end, int(i), "timed out");
      slot = ServerSlot<G>{};
      continue;
    }
    if (slot.channel.sending_pieces) {
      if (now_ms < slot.next_piece_ms) continue;
      slot.next_piece_ms = now_ms + server_end_detail::piece_wait(end, slot);
      if (server_end_detail::spaced_pieces(slot)) slot.game_state_ms = now_ms;
      server_end_detail::next_piece(end, slot);
      continue;
    }
    if (now_ms >= slot.next_snapshot_ms && slot.state != SlotState::active)
      server_end_detail::send_snapshot(end, int(i), nullptr, now_ms);
  }
}

template <class G>
bool server_snapshot_due(const ServerEnd<G>& end, int slot, int32_t now_ms) {
  if (slot < 0 || size_t(slot) >= end.slots.size()) return false;
  const ServerSlot<G>& s = end.slots[size_t(slot)];
  return s.state == SlotState::active && !s.channel.sending_pieces && now_ms >= s.next_snapshot_ms;
}

template <class G>
void server_snapshot(ServerEnd<G>& end, int slot, const SnapshotOut<typename G::Records>& snap,
                     int32_t now_ms) {
  if (slot < 0 || size_t(slot) >= end.slots.size() || !snap.player) return;
  const ServerSlot<G>& s = end.slots[size_t(slot)];
  if (s.state != SlotState::active || s.channel.sending_pieces) return;
  server_end_detail::send_snapshot(end, slot, &snap, now_ms);
}

template <class G>
void server_command(ServerEnd<G>& end, int slot, std::string_view text) {
  if (slot >= 0) {
    if (size_t(slot) < end.slots.size() && end.slots[size_t(slot)].state != SlotState::free)
      server_end_detail::add_command(end, slot, text);
    return;
  }
  if (end.config.keep_told_all && end.told_all.size() < 512) end.told_all.emplace_back(text);
  for (size_t i = 0; i < end.slots.size(); i++)
    if (end.slots[i].state >= SlotState::primed) server_end_detail::add_command(end, int(i), text);
}

template <class G>
void server_set_string(ServerEnd<G>& end, int index, std::string_view value, uint64_t not_to) {
  if (index < 0 || index >= kConfigStringsOf<typename G::Records>) return;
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
      server_command(end, -1, text);
      return;
    }
    for (size_t i = 0; i < end.slots.size(); i++)
      if (end.slots[i].state >= SlotState::primed && (i >= 64 || !((not_to >> i) & 1)))
        server_command(end, int(i), text);
  };
  if (value.size() < server_end_detail::kStringPiece) {
    tell("cs", value);
    return;
  }
  // A long one in pieces: the first, the middle ones, the last.
  const size_t step = server_end_detail::kStringPiece - 1;
  for (size_t sent = 0; sent < value.size(); sent += step) {
    const size_t remaining = value.size() - sent;
    tell(sent == 0                                     ? "bcs0"
         : remaining < server_end_detail::kStringPiece ? "bcs2"
                                                       : "bcs1",
         value.substr(sent, step));
  }
}

template <class G>
void server_drop(ServerEnd<G>& end, int index, std::string_view reason) {
  if (index < 0 || size_t(index) >= end.slots.size()) return;
  ServerSlot<G>& slot = end.slots[size_t(index)];
  if (slot.state == SlotState::free || slot.state == SlotState::zombie) return;
  // Its address may ask for a challenge again.
  for (ServerChallenge& c : end.challenges)
    if (c.ms >= 0 && c.address == slot.address) {
      c.connected = false;
      break;
    }
  std::string told = "print \"";
  if (end.leave_line) {
    told += end.leave_line(slot.name, reason);
  } else {
    told += slot.name;
    told += "^7 ";
    told += reason;
    told += "\n";
  }
  told += '"';
  server_command(end, -1, told);
  slot.dropped_early = slot.state != SlotState::active;
  if (slot.dropped_early) slot.next_snapshot_ms = std::min(slot.next_snapshot_ms, end.now_ms);
  slot.state = SlotState::zombie;
  server_end_detail::event(end, EventKind::dropped, index, std::string(reason));
  std::string last = "disconnect \"";
  last += reason;
  last += '"';
  server_end_detail::add_command(end, index, last);
}

}  // namespace ge::gen3
