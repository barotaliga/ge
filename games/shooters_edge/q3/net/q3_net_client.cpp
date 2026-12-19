// The client end's working: the handshake's steps, a message out built from what the stream
// holds, the server's messages unmasked and read, its commands acted on.
//
// ge:summary Quake III Arena's client end: handshake steps, messages out, the stream in
// ge:keywords q3 client-end handshake connect usercmd packet-repeats server-command bcs
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_net_test.cpp
#include "shooters_edge/q3/net/q3_net_client.hpp"

#include <algorithm>
#include <cstring>

#include "gen3/oob.hpp"
#include "shooters_edge/q3/server/q3_client_message.hpp"

namespace shooters_edge::net {

namespace {

using ge::net::Address;

constexpr int32_t kLongAgo = -1000000;    // a time that makes the next step due at once
constexpr int32_t kIdleMessageMs = 1000;  // between messages while no level is held
constexpr int32_t kDeafMs = 3000;         // the server's silence before its `disconnect` counts
constexpr int kSystemInfo = kQ3CsSystemInfo;

void put(Q3ClientEnd& end, std::span<const uint8_t> datagram) {
  end.bytes_out += datagram.size();
  end.send(end.server, datagram);
}

void event(Q3ClientEnd& end, Q3ClientEvent::Kind kind, std::string text = {},
           int32_t sequence = 0) {
  end.events.push_back({kind, std::move(text), sequence});
}

// A line for the player's console; a console nobody reads is not let grow without end.
void note(Q3ClientEnd& end, std::string line) {
  if (end.notes.size() < 256) end.notes.push_back(std::move(line));
}

// One block of the file being fetched: the awaited one is kept and acknowledged, any other
// is one the server sent again.
void take_block(Q3ClientEnd& end, Q3DownloadBlock& d) {
  Q3ClientEnd::Fetch& f = end.fetch;
  if (f.name.empty()) {
    if (d.block == 0) note(end, "The server began sending a file nobody asked it for. Ignored.");
    return;
  }
  if (d.block != (f.block & 0xFFFF)) return;
  if (d.block == 0 && f.block == 0) {
    if (d.file_size < 0) {
      f = {};
      event(end, Q3ClientEvent::Kind::unfetched, std::move(d.refusal));
      return;
    }
    f.size = d.file_size;
    f.bytes.reserve(size_t(d.file_size));
  }
  f.bytes.insert(f.bytes.end(), d.bytes.begin(), d.bytes.end());
  q3_client_command(end, "nextdl " + std::to_string(f.block));
  f.block++;
  if (!d.bytes.empty()) return;
  // The empty block ends the file.
  std::string name = std::move(f.name);
  f.name.clear();
  if (int64_t(f.bytes.size()) == int64_t(f.size))
    event(end, Q3ClientEvent::Kind::fetched, std::move(name));
  else
    event(end, Q3ClientEvent::Kind::unfetched,
          "The file came " + std::to_string(f.bytes.size()) + " bytes long, not the " +
              std::to_string(f.size) + " promised.");
}

void over(Q3ClientEnd& end, std::string why, bool broken = false) {
  end.stage = Q3ClientStage::idle;
  event(end, Q3ClientEvent::Kind::dropped, std::move(why));
  end.events.back().broken = broken;
}

// One message out (§ A MESSAGE OUT).
void write_message(Q3ClientEnd& end, int32_t now_ms) {
  uint8_t buffer[ge::gen3::kMaxMessage];
  ge::gen3::BitWriter w{buffer};
  const Q3ServerStream& s = end.stream;
  ge::gen3::write_client_head(w, {end.server_id, end.server_message, s.command_sequence});
  for (int32_t c = s.command_acknowledged + 1; c <= end.command_sequence; c++) {
    ge::gen3::write_client_command(w, c,
                                   end.commands[size_t(c & (ge::gen3::kReliableCommands - 1))]);
    end.command_sends++;
  }

  const int repeats = std::clamp(end.config.packet_repeats, 0, 5);
  const int32_t sequence = end.channel.outgoing_sequence;
  const Q3ClientEnd::Sent& before =
      end.sent[size_t((sequence - 1 - repeats) & (ge::gen3::kSnapshotBackup - 1))];
  const int count = std::min(end.move_number - before.move_number, ge::gen3::kMovesAMessage);
  if (count >= 1) {
    Q3Command list[ge::gen3::kMovesAMessage];
    for (int i = 0; i < count; i++)
      list[i] = end.moves[size_t((end.move_number - count + i + 1) & (kQ3MovesHeld - 1))];
    // A delta only from the newest message, and only if that was a snapshot we could use.
    const bool delta = !end.config.no_delta &&
                       end.recording.stage != Q3Recording::Stage::await_whole && s.newest.valid &&
                       end.server_message == s.newest.message;
    const uint32_t key =
        ge::gen3::move_key(s.game.checksum_feed, end.server_message, s.command(s.command_sequence));
    q3_write_client_moves(w, delta, key, {list, size_t(count)});
    end.moves_out += uint64_t(count);
  }
  ge::gen3::write_client_end(w);
  if (end.config.show_send)
    note(end, "out: message " + std::to_string(sequence) + ", " + std::to_string(w.size()) +
                  " bytes, " + std::to_string(std::max(count, 0)) + " moves");
  end.sent[size_t(sequence & (ge::gen3::kSnapshotBackup - 1))] = {end.move_number, now_ms};
  end.last_send_ms = now_ms;
  end.messages_out++;

  ge::gen3::mask_client_message({buffer, w.size()}, end.challenge, s.commands);
  uint8_t out[ge::gen3::kMaxPacket];
  size_t n = ge::gen3::channel_transmit(end.channel, {buffer, w.size()}, out);
  if (n) put(end, {out, n});
  // A client's message rarely needs pieces; when it does they all go at once.
  while (end.channel.sending_pieces) {
    n = ge::gen3::channel_next_piece(end.channel, out);
    if (n) put(end, {out, n});
  }
}

void set_string(Q3ClientEnd& end, int index, std::string value) {
  if (index < 0 || index >= ge::gen3::kConfigStrings) return;
  end.stream.game.strings[size_t(index)] = std::move(value);
  if (index == kSystemInfo)
    end.server_id = ge::gen3::packet_number(
        ge::gen3::packet_info_value(end.stream.game.strings[size_t(index)], "sv_serverid"));
}

// One new server command acted on and told.
// How long ago the newest message went whose last move the snapshot's player has already run.
int32_t round_trip(const Q3ClientEnd& end, int32_t now_ms) {
  const int32_t ran = end.stream.newest.player.command_time;
  const int32_t newest = end.channel.outgoing_sequence - 1;
  for (int32_t back = 0; back < ge::gen3::kSnapshotBackup && newest - back >= 0; back++) {
    const Q3ClientEnd::Sent& sent =
        end.sent[size_t((newest - back) & (ge::gen3::kSnapshotBackup - 1))];
    if (sent.move_number <= 0 || sent.move_number + kQ3MovesHeld <= end.move_number) break;
    if (end.moves[size_t(sent.move_number & (kQ3MovesHeld - 1))].server_time <= ran)
      return std::clamp(now_ms - sent.ms, 0, 999);
  }
  return 999;
}

void take_command(Q3ClientEnd& end, int32_t sequence, int32_t now_ms) {
  std::string text = end.stream.command(sequence);
  std::vector<std::string> words;
  ge::gen3::line_words(text, words);
  const auto word = [&words](size_t i) { return i < words.size() ? words[i] : std::string(); };
  if (word(0) == "disconnect") {
    const std::string why = words.size() > 1 ? word(1) : "Server disconnected";
    q3_client_disconnect(end, now_ms);
    event(end, Q3ClientEvent::Kind::dropped, why);
    return;
  }
  // A config string's change, whole or the last of its pieces, is written where it belongs.
  const bool piece = word(0) == "bcs0" || word(0) == "bcs1";
  const int index = q3_take_string_command(end.stream.game, end.long_string, text);
  if (piece) return;
  if (index == kSystemInfo) set_string(end, index, end.stream.game.strings[size_t(index)]);
  event(end, Q3ClientEvent::Kind::command, std::move(text), sequence);
}

// One block of the recording: the message's sequence, its length, its bytes.
void keep_block(Q3Recording& r, int32_t sequence, std::span<const uint8_t> message) {
  const auto word = [&r](int32_t v) {
    for (int shift = 0; shift < 32; shift += 8) r.bytes.push_back(uint8_t(uint32_t(v) >> shift));
  };
  word(sequence);
  word(int32_t(message.size()));
  r.bytes.insert(r.bytes.end(), message.begin(), message.end());
  r.blocks++;
}

// Whether the message just read belongs in the recording, by where the recording stands.
bool recorded(Q3ClientEnd& end, const Q3MessageNews& news) {
  using Stage = Q3Recording::Stage;
  Stage& stage = end.recording.stage;
  if (stage == Stage::off) return false;
  // A game state is a fresh start wherever the recording stood: what follows it is whole.
  if (news.game_state) stage = Stage::running;
  if (stage == Stage::await_whole && news.snapshot_valid && end.stream.newest.delta_message < 0)
    stage = Stage::running;
  return stage == Stage::running;
}

void take_message(Q3ClientEnd& end, std::span<const uint8_t> message, int32_t now_ms) {
  uint8_t plain[ge::gen3::kMaxMessage];
  if (message.size() > sizeof plain) return;
  std::memcpy(plain, message.data(), message.size());
  const int32_t sequence = end.channel.incoming_sequence;
  ge::gen3::mask_server_message({plain, message.size()}, end.challenge, sequence,
                                end.commands[size_t(ge::gen3::peek_acknowledged(message) &
                                                    (ge::gen3::kReliableCommands - 1))]);
  end.server_message = sequence;
  end.last_packet_ms = now_ms;
  end.messages_in++;
  if (end.on_message) end.on_message(sequence, {plain, message.size()});
  Q3MessageNews news;
  std::string error;
  if (!q3_read_server_message(end.stream, sequence, {plain, message.size()}, news, error)) {
    over(end, error, true);
    return;
  }
  if (recorded(end, news)) {
    if (news.game_state) end.recording.state_at = int64_t(end.recording.bytes.size());
    keep_block(end.recording, sequence, {plain, message.size()});
  }
  // An acknowledgement no server of ours could mean: nothing of ours is owed again for it.
  if (end.stream.command_acknowledged < end.command_sequence - ge::gen3::kReliableCommands)
    end.stream.command_acknowledged = end.command_sequence;
  if (news.game_state) {
    end.game_states++;
    end.long_string.clear();
    set_string(end, kSystemInfo, end.stream.game.strings[size_t(kSystemInfo)]);
    end.stage = Q3ClientStage::primed;
    // A server that checks packs lets nobody in before this.
    if (ge::gen3::packet_info_value(end.stream.game.strings[size_t(kSystemInfo)], "sv_pure") == "1")
      q3_client_command(end, ge::gen3::pure_claim(end.config.packs, end.stream.game.checksum_feed,
                                                  end.server_id));
    event(end, Q3ClientEvent::Kind::game_state);
  }
  for (Q3DownloadBlock& d : news.downloads) take_block(end, d);
  for (int32_t c = news.first_command; c <= news.last_command; c++) {
    take_command(end, c, now_ms);
    if (end.stage == Q3ClientStage::idle) return;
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
    if (end.stage == Q3ClientStage::primed && !(end.stream.newest.flags & ge::gen3::kSnapNotActive))
      end.stage = Q3ClientStage::active;
    end.ping_ms = round_trip(end, now_ms);
    event(end, Q3ClientEvent::Kind::snapshot, {}, sequence);
  }
}

void take_out_of_band(Q3ClientEnd& end, const Address& from, std::span<const uint8_t> datagram,
                      int32_t now_ms) {
  ge::gen3::OobPacket packet;
  if (!ge::gen3::read_oob(datagram, packet, false)) return;
  const std::string_view command = packet.command();
  if (!ge::net::same_host(from, end.server)) {
    if (ge::gen3::same_word(command, "connectResponse"))
      note(end, "A connect answer came from " + ge::net::to_string(from) + ", not from " +
                    ge::net::to_string(end.server) + ". Ignored.");
    return;
  }
  if (ge::gen3::same_word(command, "challengeResponse")) {
    if (end.stage != Q3ClientStage::asking) {
      note(end, "A challenge nobody asked for came. Ignored.");
      return;
    }
    end.challenge = ge::gen3::packet_number(packet.word(1));
    end.offered = std::string(packet.word(2));
    end.stage = Q3ClientStage::connecting;
    end.server = from;
    end.tries = 0;
    end.step_ms = kLongAgo;
  } else if (ge::gen3::same_word(command, "connectResponse")) {
    if (end.stage != Q3ClientStage::connecting) {
      note(end, end.stage > Q3ClientStage::connecting
                    ? "A second connect answer came. Ignored."
                    : "A connect answer came while not connecting. Ignored.");
      return;
    }
    end.server = from;
    end.channel = ge::gen3::Channel{};
    end.channel.client = true;
    end.channel.qport = end.config.qport;
    end.stage = Q3ClientStage::connected;
    end.last_packet_ms = now_ms;
    end.last_send_ms = kLongAgo;
  } else if (ge::gen3::same_word(command, "print")) {
    if (end.stage == Q3ClientStage::asking || end.stage == Q3ClientStage::connecting)
      event(end, Q3ClientEvent::Kind::refused, packet.rest);
    else if (end.stage >= Q3ClientStage::connected)
      event(end, Q3ClientEvent::Kind::printed, packet.rest);
  } else if (ge::gen3::same_word(command, "echo")) {
    put(end, ge::gen3::oob_text(packet.word(1)));  // a server's echo: its first word, back to it
  } else if (ge::gen3::same_word(command, "disconnect")) {
    if (end.stage >= Q3ClientStage::connected && from == end.server &&
        now_ms - end.last_packet_ms >= kDeafMs)
      over(end, "Server disconnected for unknown reason");
  }
}

}  // namespace

const char* q3_client_stage_name(Q3ClientStage s) {
  switch (s) {
    case Q3ClientStage::idle:
      return "idle";
    case Q3ClientStage::asking:
      return "asking";
    case Q3ClientStage::connecting:
      return "connecting";
    case Q3ClientStage::connected:
      return "connected";
    case Q3ClientStage::primed:
      return "primed";
    case Q3ClientStage::active:
      return "active";
  }
  return "?";
}

void q3_client_start(Q3ClientEnd& end, const Q3ClientConfig& config, Q3Send send) {
  end = Q3ClientEnd{};
  end.config = config;
  end.send = std::move(send);
}

void q3_client_record(Q3ClientEnd& end) {
  Q3Recording& r = end.recording;
  r = Q3Recording{};
  if (!end.stream.has_game) {
    r.stage = Q3Recording::Stage::await_state;
    return;
  }
  // The game state as it stands now, in a message of our own making: the commands the end has
  // already taken are behind it, so the file's later ones follow on.
  std::vector<uint8_t> buffer(ge::gen3::kMaxMessage);
  ge::gen3::BitWriter w{buffer};
  w.write_long(end.command_sequence);
  Q3GameState now = end.stream.game;
  now.command_sequence = end.stream.command_sequence;
  q3_write_game_state(w, now);
  w.write_byte(ge::gen3::kSvcEnd);
  if (w.overflowed) {
    // Too much for one message: wait for the server's next game state instead.
    r.stage = Q3Recording::Stage::await_state;
    return;
  }
  keep_block(r, end.server_message, {buffer.data(), w.size()});
  r.stage = Q3Recording::Stage::await_whole;
}

void q3_client_record_stop(Q3ClientEnd& end) {
  Q3Recording& r = end.recording;
  if (r.stage == Q3Recording::Stage::off) return;
  for (int i = 0; i < 8; i++) r.bytes.push_back(0xff);
  r.stage = Q3Recording::Stage::off;
}

void q3_client_connect(Q3ClientEnd& end, const Address& server, int32_t now_ms) {
  const Q3ClientConfig config = end.config;
  Q3Send send = std::move(end.send);
  auto on_message = std::move(end.on_message);
  Q3Recording recording = std::move(end.recording);
  q3_client_start(end, config, std::move(send));
  end.on_message = std::move(on_message);
  // A recording asked for before the connection waits for its game state.
  end.recording = std::move(recording);
  if (end.recording.stage != Q3Recording::Stage::off)
    end.recording.stage = Q3Recording::Stage::await_state;
  end.server = server;
  end.stage = Q3ClientStage::asking;
  end.step_ms = kLongAgo;
  end.last_packet_ms = now_ms;
}

void q3_client_receive(Q3ClientEnd& end, const Address& from, std::span<const uint8_t> datagram,
                       int32_t now_ms) {
  if (end.stage == Q3ClientStage::idle) return;
  if (ge::gen3::is_out_of_band(datagram)) {
    take_out_of_band(end, from, datagram, now_ms);
    return;
  }
  if (end.stage < Q3ClientStage::connected || from != end.server) return;
  if (datagram.size() < 4) {
    note(end, ge::net::to_string(from) + " sent a packet too short to be one. Ignored.");
    return;
  }
  std::span<const uint8_t> message;
  if (ge::gen3::channel_process(end.channel, datagram, message) != ge::gen3::ChannelRead::message)
    return;
  end.bytes_in += datagram.size();
  take_message(end, message, now_ms);
}

void q3_client_frame(Q3ClientEnd& end, int32_t now_ms) {
  switch (end.stage) {
    case Q3ClientStage::idle:
      return;
    case Q3ClientStage::asking:
    case Q3ClientStage::connecting: {
      if (now_ms - end.step_ms < end.config.resend_ms) return;
      end.step_ms = now_ms;
      end.tries++;
      if (end.stage == Q3ClientStage::asking) {
        put(end, ge::gen3::oob_text(end.config.ask.empty() ? std::string("getchallenge")
                                                           : "getchallenge " + end.config.ask));
        return;
      }
      std::string info = end.config.info.substr(0, ge::gen3::kInfoChars - 1);
      ge::gen3::packet_info_set(info, "protocol", std::to_string(kQ3Protocol));
      ge::gen3::packet_info_set(info, "qport", std::to_string(end.config.qport));
      ge::gen3::packet_info_set(info, "challenge", std::to_string(end.challenge));
      put(end, ge::gen3::oob_connect(info));
      return;
    }
    default:
      break;
  }
  if (now_ms - end.last_packet_ms > end.config.timeout_ms) {
    over(end, "Server connection timed out");
    return;
  }
  if (end.stage == Q3ClientStage::connected && now_ms - end.last_send_ms >= kIdleMessageMs)
    write_message(end, now_ms);
}

void q3_client_move(Q3ClientEnd& end, const Q3Command& move, int32_t now_ms) {
  if (end.stage < Q3ClientStage::primed) return;
  end.move_number++;
  end.moves[size_t(end.move_number & (kQ3MovesHeld - 1))] = move;
  const int32_t gap = 1000 / std::clamp(end.config.max_packets, 15, 125);
  if (now_ms - end.last_send_ms < gap) return;
  write_message(end, now_ms);
}

void q3_client_idle(Q3ClientEnd& end, int32_t now_ms) {
  if (end.stage < Q3ClientStage::primed) return;
  const int32_t gap = 1000 / std::clamp(end.config.max_packets, 15, 125);
  if (now_ms - end.last_send_ms >= gap) write_message(end, now_ms);
}

void q3_client_command(Q3ClientEnd& end, std::string_view text) {
  if (end.stage < Q3ClientStage::connected) return;
  // More unacknowledged than the ring holds: the link is broken.
  if (end.command_sequence - end.stream.command_acknowledged >= ge::gen3::kReliableCommands) {
    over(end, "Client command overflow", true);
    return;
  }
  end.command_sequence++;
  end.commands[size_t(end.command_sequence & (ge::gen3::kReliableCommands - 1))] =
      ge::gen3::wire_text(text);
}

void q3_client_fetch(Q3ClientEnd& end, std::string_view name) {
  end.fetch = {};
  end.fetch.name = name;
  q3_client_command(end, "download " + std::string(name));
}

void q3_client_set_info(Q3ClientEnd& end, std::string_view info) {
  end.config.info = std::string(info);
  if (end.stage >= Q3ClientStage::connected)
    q3_client_command(end, "userinfo \"" + end.config.info + "\"");
}

void q3_client_disconnect(Q3ClientEnd& end, int32_t now_ms) {
  if (end.stage >= Q3ClientStage::connected) {
    q3_client_command(end, "disconnect");
    for (int i = 0; i < 3 && end.stage != Q3ClientStage::idle; i++) write_message(end, now_ms);
  }
  end.stage = Q3ClientStage::idle;
}

}  // namespace shooters_edge::net
