// The client end's working, for a game's records and move (client_end.hpp): the handshake's
// steps, a message out built from what the stream holds, the server's messages unmasked and read,
// its commands acted on. A game includes this in one file and instantiates the templates there.
//
// ge:summary The client end's working: handshake steps, messages out, the stream in
// ge:keywords client-end handshake connect usercmd packet-repeats server-command bcs instantiate
// ge:skill gen3 net
// ge:test tests/gen3_client_end_test.cpp
#pragma once

#include <algorithm>
#include <cstring>

#include "gen3/client_end.hpp"
#include "gen3/client_message.hpp"
#include "gen3/oob.hpp"
#include "gen3/tail.hpp"

namespace ge::gen3 {

namespace client_end_detail {

inline constexpr int32_t kLongAgo = -1000000;    // a time that makes the next step due at once
inline constexpr int32_t kIdleMessageMs = 1000;  // between messages while no level is held
inline constexpr int32_t kPieceWaitMs =
    2000;                                 // for the next piece of one, longer than any rate takes
inline constexpr int32_t kDeafMs = 3000;  // the server's silence before its `disconnect` counts
inline constexpr int kSystemInfo = kCsSystemInfo;

template <class G>
void put(ClientEnd<G>& end, std::span<const uint8_t> datagram) {
  end.bytes_out += datagram.size();
  end.send(end.server, datagram);
}

template <class G>
void event(ClientEnd<G>& end, ClientEvent::Kind kind, std::string text = {}, int32_t sequence = 0) {
  end.events.push_back({kind, std::move(text), sequence});
}

// A line for the player's console; a console nobody reads is not let grow without end.
template <class G>
void note(ClientEnd<G>& end, std::string line) {
  if (end.notes.size() < 256) end.notes.push_back(std::move(line));
}

// One block of the file being fetched: the awaited one is kept and acknowledged, any other
// is one the server sent again.
template <class G>
void take_block(ClientEnd<G>& end, DownloadBlock& d) {
  auto& f = end.fetch;
  if (f.name.empty()) {
    if (d.block == 0) note(end, "The server began sending a file nobody asked it for. Ignored.");
    return;
  }
  if (d.block != (f.block & 0xFFFF)) return;
  if (d.block == 0 && f.block == 0) {
    if (d.file_size < 0) {
      f = {};
      event(end, ClientEvent::Kind::unfetched, std::move(d.refusal));
      return;
    }
    f.size = d.file_size;
    f.bytes.reserve(size_t(d.file_size));
  }
  f.bytes.insert(f.bytes.end(), d.bytes.begin(), d.bytes.end());
  client_command(end, "nextdl " + std::to_string(f.block));
  f.block++;
  if (!d.bytes.empty()) return;
  // The empty block ends the file.
  std::string name = std::move(f.name);
  f.name.clear();
  if (int64_t(f.bytes.size()) == int64_t(f.size))
    event(end, ClientEvent::Kind::fetched, std::move(name));
  else
    event(end, ClientEvent::Kind::unfetched,
          "The file came " + std::to_string(f.bytes.size()) + " bytes long, not the " +
              std::to_string(f.size) + " promised.");
}

template <class G>
void over(ClientEnd<G>& end, std::string why, bool broken = false) {
  end.stage = ClientStage::idle;
  event(end, ClientEvent::Kind::dropped, std::move(why));
  end.events.back().broken = broken;
}

// Whether the level's game state is on its way in pieces: seconds of them at a low rate. Some
// servers take a message that does not know the level yet as "the game state was lost", send it
// again, and queue all that follows behind it faster than the rate empties the queue: a pack
// asked for then never comes whole. A piece that stays away this long was lost: we are heard again.
template <class G>
bool state_coming(const ClientEnd<G>& end, int32_t now_ms) {
  return end.channel.piece_sequence > end.channel.incoming_sequence &&
         now_ms - end.piece_ms < kPieceWaitMs;
}

// One message out (§ A MESSAGE OUT).
template <class G>
void write_message(ClientEnd<G>& end, int32_t now_ms) {
  uint8_t buffer[kMessageBytesOf<typename G::Records>];
  BitWriter w{buffer};
  const ServerStream<typename G::Records>& s = end.stream;
  write_client_head(w, {end.server_id, end.server_message, s.command_sequence});
  for (int32_t c = s.command_acknowledged + 1; c <= end.command_sequence; c++) {
    write_client_command(w, c,
                         end.commands[size_t(c & (kReliableCommandsOf<typename G::Records> - 1))]);
    end.command_sends++;
  }

  const int repeats = std::clamp(end.config.packet_repeats, 0, 5);
  const int32_t sequence = end.channel.outgoing_sequence;
  const auto& before = end.sent[size_t((sequence - 1 - repeats) & (kSnapshotBackup - 1))];
  const int count =
      std::min(end.move_number - std::max(before.move_number, end.moves_before), kMovesAMessage);
  if (count >= 1) {
    typename G::Command list[kMovesAMessage];
    for (int i = 0; i < count; i++)
      list[i] = end.moves[size_t((end.move_number - count + i + 1) & (kMovesHeld - 1))];
    // A delta only from the newest message, and only if that was a snapshot we could use.
    const bool delta = !end.config.no_delta &&
                       end.recording.stage != ClientRecording::Stage::await_whole &&
                       s.newest.valid && end.server_message == s.newest.message;
    const uint32_t key =
        move_key(s.game.checksum_feed, end.server_message, s.command(s.command_sequence));
    write_client_moves(w, delta, key, std::span<const typename G::Command>(list, size_t(count)),
                       G::write_command_keyed);
    end.moves_out += uint64_t(count);
  }
  write_client_end(w);
  const size_t size = w.overflowed ? w.size() : tail_close(buffer, w.size(), end.tail);
  if (end.config.show_send)
    note(end, "out: message " + std::to_string(sequence) + ", " + std::to_string(size) +
                  " bytes, " + std::to_string(std::max(count, 0)) + " moves");
  end.sent[size_t(sequence & (kSnapshotBackup - 1))] = {end.move_number, now_ms};
  end.last_send_ms = now_ms;
  end.messages_out++;

  mask_client_message({buffer, size}, end.challenge, s.commands);
  uint8_t out[kMaxPacket];
  size_t n = channel_transmit(end.channel, {buffer, size}, out);
  if (n) put(end, {out, n});
  // A client's message rarely needs pieces; when it does they all go at once.
  while (end.channel.sending_pieces) {
    n = channel_next_piece(end.channel, out);
    if (n) put(end, {out, n});
  }
}

template <class G>
void set_string(ClientEnd<G>& end, int index, std::string value) {
  if (index < 0 || index >= kConfigStringsOf<typename G::Records>) return;
  end.stream.game.strings[size_t(index)] = std::move(value);
  if (index == kSystemInfo)
    end.server_id =
        packet_number(packet_info_value(end.stream.game.strings[size_t(index)], "sv_serverid"));
}

// One new server command acted on and told.
// How long ago the newest message went whose last move the snapshot's player has already run.
template <class G>
int32_t round_trip(const ClientEnd<G>& end, int32_t now_ms) {
  const int32_t ran = end.stream.newest.player.command_time;
  const int32_t newest = end.channel.outgoing_sequence - 1;
  for (int32_t back = 0; back < kSnapshotBackup && newest - back >= 0; back++) {
    const auto& sent = end.sent[size_t((newest - back) & (kSnapshotBackup - 1))];
    if (sent.move_number <= end.moves_before || sent.move_number + kMovesHeld <= end.move_number)
      break;
    if (end.moves[size_t(sent.move_number & (kMovesHeld - 1))].server_time <= ran)
      return std::clamp(now_ms - sent.ms, 0, 999);
  }
  return 999;
}

template <class G>
void take_command(ClientEnd<G>& end, int32_t sequence, int32_t now_ms) {
  std::string text = end.stream.command(sequence);
  std::vector<std::string> words;
  line_words(text, words);
  const auto word = [&words](size_t i) { return i < words.size() ? words[i] : std::string(); };
  if (word(0) == "disconnect") {
    const std::string why = words.size() > 1 ? word(1) : "Server disconnected";
    client_disconnect(end, now_ms);
    event(end, ClientEvent::Kind::dropped, why);
    return;
  }
  // A config string's change, whole or the last of its pieces, is written where it belongs.
  const bool piece = word(0) == "bcs0" || word(0) == "bcs1";
  const int index = take_string_command(end.stream.game.strings, end.long_string, text);
  if (piece) return;
  if (index == kSystemInfo) set_string(end, index, end.stream.game.strings[size_t(index)]);
  event(end, ClientEvent::Kind::command, std::move(text), sequence);
}

// One block of the recording: the message's sequence, its length, its bytes.
inline void keep_block(ClientRecording& r, int32_t sequence, std::span<const uint8_t> message) {
  const auto word = [&r](int32_t v) {
    for (int shift = 0; shift < 32; shift += 8) r.bytes.push_back(uint8_t(uint32_t(v) >> shift));
  };
  word(sequence);
  word(int32_t(message.size()));
  r.bytes.insert(r.bytes.end(), message.begin(), message.end());
  r.blocks++;
}

// Whether the message just read belongs in the recording, by where the recording stands.
template <class G>
bool recorded(ClientEnd<G>& end, const MessageNews& news) {
  using Stage = ClientRecording::Stage;
  Stage& stage = end.recording.stage;
  if (stage == Stage::off) return false;
  // A game state is a fresh start wherever the recording stood: what follows it is whole.
  if (news.game_state) stage = Stage::running;
  if (stage == Stage::await_whole && news.snapshot_valid && end.stream.newest.delta_message < 0)
    stage = Stage::running;
  return stage == Stage::running;
}

template <class G>
void take_message(ClientEnd<G>& end, std::span<const uint8_t> message, int32_t now_ms) {
  uint8_t plain[kMessageBytesOf<typename G::Records>];
  if (message.size() > sizeof plain) return;
  std::memcpy(plain, message.data(), message.size());
  const int32_t sequence = end.channel.incoming_sequence;
  mask_server_message({plain, message.size()}, end.challenge, sequence,
                      end.commands[size_t(peek_acknowledged(message) &
                                          (kReliableCommandsOf<typename G::Records> - 1))]);
  end.server_message = sequence;
  end.last_packet_ms = now_ms;
  end.messages_in++;
  if (end.on_message) end.on_message(sequence, {plain, message.size()});
  MessageNews news;
  std::string error;
  if (!read_server_message(end.stream, sequence, {plain, message.size()}, news, error)) {
    over(end, error, true);
    return;
  }
  if (recorded(end, news)) {
    if (news.game_state) end.recording.state_at = int64_t(end.recording.bytes.size());
    if (end.kept_tail.empty()) {
      keep_block(end.recording, sequence, {plain, message.size()});
    } else {  // behind what the server said there, if it did
      std::vector<uint8_t> block(plain, plain + message.size());
      if (news.tail.empty()) block.insert(block.end(), kTailMark, kTailMark + sizeof kTailMark);
      block.insert(block.end(), end.kept_tail.begin(), end.kept_tail.end());
      if (block.size() <= sizeof plain)
        keep_block(end.recording, sequence, block);
      else
        keep_block(end.recording, sequence, {plain, message.size()});
    }
  }
  end.kept_tail.clear();
  // An acknowledgement no server of ours could mean: nothing of ours is owed again for it.
  if (end.stream.command_acknowledged <
      end.command_sequence - kReliableCommandsOf<typename G::Records>)
    end.stream.command_acknowledged = end.command_sequence;
  if (news.game_state) {
    end.game_states++;
    end.long_string.clear();
    end.moves = {};
    end.moves_before = end.move_number;
    set_string(end, kSystemInfo, end.stream.game.strings[size_t(kSystemInfo)]);
    end.stage = ClientStage::primed;
    // A server that checks packs lets nobody in before the proof.
    end.proof_owed =
        packet_info_value(end.stream.game.strings[size_t(kSystemInfo)], "sv_pure") == "1";
    if (!end.config.prove_later) client_prove(end);
    event(end, ClientEvent::Kind::game_state);
  }
  for (DownloadBlock& d : news.downloads) take_block(end, d);
  for (int32_t c = news.first_command; c <= news.last_command; c++) {
    take_command(end, c, now_ms);
    if (end.stage == ClientStage::idle) return;
  }
  if (end.config.show_net > 0) {
    std::string line = "in: message " + std::to_string(sequence) + ", " +
                       std::to_string(message.size()) + " bytes";
    if (end.config.show_net > 1) {
      if (news.game_state) line += ", a game state";
      if (news.last_command >= news.first_command)
        line += ", commands " + std::to_string(news.first_command) + " to " +
                std::to_string(news.last_command);
      if (news.snapshot_valid)
        line += end.stream.newest.delta_message >= 0
                    ? ", a snapshot from message " + std::to_string(end.stream.newest.delta_message)
                    : std::string(", a whole snapshot");
      if (!news.downloads.empty()) line += ", a file's block";
    }
    if (end.config.show_net > 2 && news.snapshot_valid)
      line += ", " + std::to_string(end.stream.newest.entity_count) + " entities";
    note(end, std::move(line));
  }
  if (news.snapshot && !news.snapshot_valid) {
    end.snapshots_thrown++;
    note(end, "A snapshot was thrown away: " + std::string(news.thrown_why) + " (message " +
                  std::to_string(sequence) + ").");
  }
  if (news.snapshot_valid) {
    end.snapshots++;
    if (end.stream.newest.delta_message >= 0) end.snapshots_delta++;
    // In the game at the first snapshot the server made for a client in it.
    if (end.stage == ClientStage::primed && !(end.stream.newest.flags & kSnapNotActive))
      end.stage = ClientStage::active;
    end.ping_ms = round_trip(end, now_ms);
    event(end, ClientEvent::Kind::snapshot, {}, sequence);
  }
}

template <class G>
void take_out_of_band(ClientEnd<G>& end, const ge::net::Address& from,
                      std::span<const uint8_t> datagram, int32_t now_ms) {
  OobPacket packet;
  if (!read_oob(datagram, packet, false)) return;
  const std::string_view command = packet.command();
  if (!ge::net::same_host(from, end.server)) {
    if (same_word(command, "connectResponse"))
      note(end, "A connect answer came from " + ge::net::to_string(from) + ", not from " +
                    ge::net::to_string(end.server) + ". Ignored.");
    return;
  }
  if (same_word(command, "challengeResponse")) {
    if (end.stage != ClientStage::asking) {
      note(end, "A challenge nobody asked for came. Ignored.");
      return;
    }
    end.challenge = packet_number(packet.word(1));
    end.offered = std::string(packet.word(2));
    end.stage = ClientStage::connecting;
    end.server = from;
    end.tries = 0;
    end.step_ms = kLongAgo;
  } else if (same_word(command, "connectResponse")) {
    if (end.stage != ClientStage::connecting) {
      note(end, end.stage > ClientStage::connecting
                    ? "A second connect answer came. Ignored."
                    : "A connect answer came while not connecting. Ignored.");
      return;
    }
    end.server = from;
    end.channel = channel_with(kMessageBytesOf<typename G::Records>);
    end.channel.client = true;
    end.channel.qport = end.config.qport;
    end.stage = ClientStage::connected;
    end.last_packet_ms = now_ms;
    end.last_send_ms = kLongAgo;
  } else if (same_word(command, "print")) {
    if (end.stage == ClientStage::asking || end.stage == ClientStage::connecting)
      event(end, ClientEvent::Kind::refused, packet.rest);
    else if (end.stage >= ClientStage::connected)
      event(end, ClientEvent::Kind::printed, packet.rest);
  } else if (same_word(command, "echo")) {
    put(end, oob_text(packet.word(1)));  // a server's echo: its first word, back to it
  } else if (same_word(command, "disconnect")) {
    if (end.stage >= ClientStage::connected && from == end.server &&
        now_ms - end.last_packet_ms >= kDeafMs)
      over(end, "Server disconnected for unknown reason");
  }
}

}  // namespace client_end_detail

template <class G>
void client_start(ClientEnd<G>& end, const ClientConfig& config, Send send) {
  end = ClientEnd<G>{};
  end.config = config;
  end.send = std::move(send);
}

template <class G>
void client_record(ClientEnd<G>& end) {
  ClientRecording& r = end.recording;
  r = ClientRecording{};
  if (!end.stream.has_game) {
    r.stage = ClientRecording::Stage::await_state;
    return;
  }
  // The game state as it stands now, in a message of our own making: the commands the end has
  // already taken are behind it, so the file's later ones follow on.
  std::vector<uint8_t> buffer(kMessageBytesOf<typename G::Records>);
  BitWriter w{buffer};
  w.write_long(end.command_sequence);
  GameState<typename G::Records> now = end.stream.game;
  now.command_sequence = end.stream.command_sequence;
  write_game_state(w, now);
  w.write_byte(kSvcEnd);
  if (w.overflowed) {
    // Too much for one message: wait for the server's next game state instead.
    r.stage = ClientRecording::Stage::await_state;
    return;
  }
  client_end_detail::keep_block(r, end.server_message, {buffer.data(), w.size()});
  r.stage = ClientRecording::Stage::await_whole;
}

template <class G>
void client_record_stop(ClientEnd<G>& end) {
  ClientRecording& r = end.recording;
  if (r.stage == ClientRecording::Stage::off) return;
  for (int i = 0; i < 8; i++) r.bytes.push_back(0xff);
  r.stage = ClientRecording::Stage::off;
}

template <class G>
void client_connect(ClientEnd<G>& end, const ge::net::Address& server, int32_t now_ms) {
  const ClientConfig config = end.config;
  Send send = std::move(end.send);
  auto on_message = std::move(end.on_message);
  ClientRecording recording = std::move(end.recording);
  client_start(end, config, std::move(send));
  end.on_message = std::move(on_message);
  // A recording asked for before the connection waits for its game state.
  end.recording = std::move(recording);
  if (end.recording.stage != ClientRecording::Stage::off)
    end.recording.stage = ClientRecording::Stage::await_state;
  end.server = server;
  end.stage = ClientStage::asking;
  end.step_ms = client_end_detail::kLongAgo;
  end.last_packet_ms = now_ms;
}

template <class G>
void client_receive(ClientEnd<G>& end, const ge::net::Address& from,
                    std::span<const uint8_t> datagram, int32_t now_ms) {
  if (end.stage == ClientStage::idle) return;
  if (is_out_of_band(datagram)) {
    client_end_detail::take_out_of_band(end, from, datagram, now_ms);
    return;
  }
  if (end.stage < ClientStage::connected || from != end.server) return;
  if (datagram.size() < 4) {
    client_end_detail::note(
        end, ge::net::to_string(from) + " sent a packet too short to be one. Ignored.");
    return;
  }
  std::span<const uint8_t> message;
  const ChannelRead read = channel_process(end.channel, datagram, message);
  if (read == ChannelRead::piece) end.piece_ms = now_ms;
  if (read != ChannelRead::message) return;
  end.bytes_in += datagram.size();
  client_end_detail::take_message(end, message, now_ms);
}

template <class G>
void client_frame(ClientEnd<G>& end, int32_t now_ms) {
  switch (end.stage) {
    case ClientStage::idle:
      return;
    case ClientStage::asking:
    case ClientStage::connecting: {
      if (now_ms - end.step_ms < end.config.resend_ms) return;
      end.step_ms = now_ms;
      end.tries++;
      if (end.stage == ClientStage::asking) {
        client_end_detail::put(end,
                               oob_text(end.config.ask.empty() ? std::string("getchallenge")
                                                               : "getchallenge " + end.config.ask));
        return;
      }
      std::string info = end.config.info.substr(0, kInfoChars - 1);
      packet_info_set(info, "protocol", std::to_string(G::kProtocol));
      packet_info_set(info, "qport", std::to_string(end.config.qport));
      packet_info_set(info, "challenge", std::to_string(end.challenge));
      client_end_detail::put(end,
                             connect_packed<G>() ? oob_connect(info) : oob_connect_plain(info));
      return;
    }
    default:
      break;
  }
  if (now_ms - end.last_packet_ms > end.config.timeout_ms) {
    client_end_detail::over(end, "Server connection timed out");
    return;
  }
  if (end.stage == ClientStage::connected &&
      now_ms - end.last_send_ms >= client_end_detail::kIdleMessageMs &&
      !client_end_detail::state_coming(end, now_ms))
    client_end_detail::write_message(end, now_ms);
}

template <class G>
void client_move(ClientEnd<G>& end, const typename G::Command& move, int32_t now_ms) {
  if (end.stage < ClientStage::primed) return;
  end.move_number++;
  end.moves[size_t(end.move_number & (kMovesHeld - 1))] = move;
  const int32_t gap = 1000 / std::clamp(end.config.max_packets, 15, 125);
  if (now_ms - end.last_send_ms < gap) return;
  client_end_detail::write_message(end, now_ms);
}

template <class G>
void client_idle(ClientEnd<G>& end, int32_t now_ms) {
  if (end.stage < ClientStage::primed) return;
  // The level told again once its packs are in comes as the first telling did.
  if (end.stage == ClientStage::primed && end.fetch.name.empty() &&
      client_end_detail::state_coming(end, now_ms))
    return;
  const int32_t gap = 1000 / std::clamp(end.config.max_packets, 15, 125);
  if (now_ms - end.last_send_ms >= gap) client_end_detail::write_message(end, now_ms);
}

template <class G>
void client_command(ClientEnd<G>& end, std::string_view text) {
  if (end.stage < ClientStage::connected) return;
  // More unacknowledged than the ring holds: the link is broken.
  if (end.command_sequence - end.stream.command_acknowledged >=
      kReliableCommandsOf<typename G::Records>) {
    client_end_detail::over(end, "Client command overflow", true);
    return;
  }
  end.command_sequence++;
  end.commands[size_t(end.command_sequence & (kReliableCommandsOf<typename G::Records> - 1))] =
      wire_text(text);
}

template <class G>
void client_fetch(ClientEnd<G>& end, std::string_view name) {
  end.fetch = {};
  end.fetch.name = name;
  client_command(end, "download " + std::string(name));
}

template <class G>
void client_set_info(ClientEnd<G>& end, std::string_view info) {
  end.config.info = std::string(info);
  if (end.stage >= ClientStage::connected)
    client_command(end, "userinfo \"" + end.config.info + "\"");
}

template <class G>
void client_disconnect(ClientEnd<G>& end, int32_t now_ms) {
  if (end.stage >= ClientStage::connected) {
    client_command(end, "disconnect");
    for (int i = 0; i < 3 && end.stage != ClientStage::idle; i++)
      client_end_detail::write_message(end, now_ms);
  }
  end.stage = ClientStage::idle;
}

}  // namespace ge::gen3
