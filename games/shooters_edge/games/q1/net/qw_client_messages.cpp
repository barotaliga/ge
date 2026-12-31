// The scripted QuakeWorld client, the server's messages (qw_client.hpp): each message applied,
// the payload read, the voice sent, a command packet from the host, and the connectionless
// answers (challenge, accept, refusals).
//
// ge:summary The scripted QuakeWorld client's messages: each applied, voice, command packets, oob
// ge:keywords qw-client apply-message payload voice command-packet oob challenge
// ge:skill net shooter
// ge:test tests/shooters_edge_qw_server_test.cpp
#include "shooters_edge/classic/recorded_start.hpp"
#include "shooters_edge/games/q1/net/qw_client_internal.hpp"

namespace shooters_edge::net {

using namespace detail::qw_client;

namespace detail::qw_client {

void apply(QwClientEnd& c, const SvcMsg& m) {
  switch (m.id) {
    case svc::serverdata:
      for (const auto& [magic, bits] : m.ext) {
        ExtFamily f{};
        if (family_of_magic(magic, f)) c.ext[f] = bits;
      }
      for (size_t i = 0; i < 10 && i < m.floats.size(); i++) c.movevars[i] = m.floats[i];
      if (c.level_recorder) {  // a new level
        c.level_from = c.level_recorder->bytes.size();
        c.level_recorder->start_line = ge::classic::recorded_start_now();
      }
      c.spawncount = m.ints[1];
      c.playernum = m.ints[2] & 0x7f;
      c.gamedir = m.strings[0];
      c.level = m.strings[1];
      c.sounds.clear();
      c.models.clear();
      c.lists_done = false;
      client_command(c, "soundlist " + std::to_string(c.spawncount) + " 0");
      break;
    case svc::soundlist:
    case svc::soundlistshort:
      on_list(c, m, false);
      break;
    case svc::modellist:
    case svc::modellistshort:
      on_list(c, m, true);
      break;
    case svc::stufftext:
      on_stufftext(c, m.strings[0]);
      break;
    case svc::spawnbaseline:
    case svc::spawnbaseline2: {
      EntityState b;
      b.number = m.ints[0];
      if (m.id == svc::spawnbaseline) {
        b.modelindex = m.ints[1];
        b.frame = m.ints[2];
        b.colormap = m.ints[3];
        b.skin = m.ints[4];
        b.origin = {m.floats[0], m.floats[2], m.floats[4]};
        b.angles = {m.floats[1], m.floats[3], m.floats[5]};
      } else {
        b = m.ents[0].state;
        b.number = m.ints[0];
      }
      if (c.baselines.size() <= static_cast<size_t>(b.number))
        c.baselines.resize(static_cast<size_t>(b.number) + 1);
      for (size_t i = 0; i < c.baselines.size(); i++) c.baselines[i].number = static_cast<int>(i);
      c.baselines[static_cast<size_t>(b.number)] = b;
      break;
    }
    case svc::spawnstatic:
    case svc::spawnstatic2:
      c.statics++;
      break;
    case svc::spawnstaticsound:
    case svc::spawnstaticsound2:
      c.static_sounds++;
      break;
    case svc::lightstyle:
      c.lightstyles++;
      break;
    case svc::updateuserinfo:
      if (m.ints[0] >= 0 && m.ints[0] < 32) {
        c.userinfos[m.ints[0]] = m.strings[0];
        c.userids[m.ints[0]] = m.ints.size() > 1 ? m.ints[1] : 0;
      }
      break;
    case svc::setinfo:
      if (m.ints[0] >= 0 && m.ints[0] < 32)
        info_set(c.userinfos[m.ints[0]], m.strings[0], m.strings[1]);
      break;
    case svc::updatefrags:
      if (m.ints[0] >= 0 && m.ints[0] < 32) c.frags[m.ints[0]] = m.ints[1];
      break;
    case svc::updatestat:
    case svc::updatestatlong:
      if (m.ints[0] >= 0 && m.ints[0] < kStats) c.stats[m.ints[0]] = m.ints[1];
      break;
    case svc::chokecount:
      c.choked = static_cast<uint32_t>(std::max(0, m.ints[0]));
      break;
    case svc::print:
      c.prints.push_back(m.strings[0]);
      break;
    case svc::sound:
    case svc::soundextended:
      if (m.ints.size() >= 5 && m.floats.size() >= 3)
        c.heard.push_back({m.ints[0],
                           m.ints[1],
                           m.ints[4],
                           static_cast<float>(m.ints[2]) / 255.f,
                           static_cast<float>(m.ints[3]) / 64.f,
                           {m.floats[0], m.floats[1], m.floats[2]}});
      break;
    case svc::damage:
      if (m.ints.size() >= 2 && m.floats.size() >= 3)
        c.hurt.push_back({m.ints[0], m.ints[1], {m.floats[0], m.floats[1], m.floats[2]}});
      break;
    case svc::centerprint:
      c.centerprints.push_back(m.strings[0]);
      break;
    case svc::playerinfo:
      if (m.player.slot >= 0 && m.player.slot < 32) {
        c.players[m.player.slot] = m.player;
        c.player_seen[m.player.slot] = true;
        c.player_at[m.player.slot] = c.now;
      }
      break;
    case svc::ge_moved:       // the newest of the moves through the node the server ran
      if (!m.ints.empty()) {  // its low 16 bits: the nearest at or below the newest move sent
        const uint32_t low = static_cast<uint32_t>(m.ints[0]) & 0xFFFFu;
        c.moved_seq = c.ch.outgoing_sequence - ((c.ch.outgoing_sequence - low) & 0xFFFFu);
        c.native_moved = true;
      }
      break;
    case svc::setangle: {
      for (size_t i = 0; i < 3 && i < m.floats.size(); i++) c.set_angles[i] = m.floats[i];
      c.set_kind = m.ints.empty() ? -1 : m.ints[0];
      c.set_turn = 0;
      // A teleport or a respawn under the high-lag teleport: the commands in flight turned as the
      // server turns them, so the prediction walks him where the server will.
      const auto kind = static_cast<cp::TurnKind>(c.set_kind < 0 ? 0 : c.set_kind);
      if (c.set_kind > 0 && c.cfg.lag_turn) {
        sh::Vec3f view;  // from 0: what comes back is the turn alone
        cp::lag_turn_client(kind, {c.set_angles[0], c.set_angles[1], c.set_angles[2]},
                            moves_applied(c), c.ch.outgoing_sequence, c.sent, c.sent_seq, view);
        if (kind == cp::TurnKind::teleport) c.set_turn = view.y;
      }
      c.setangles++;
      break;
    }
    case svc::download:
      on_download(c, m);
      break;
    case svc::ge_origin:
      // The archive the download asked for comes out of; told before the download's first block.
      if (c.dl.active && m.strings.size() == 3 && m.ints.size() == 5 && m.strings[0] == c.dl.name) {
        c.dl.has_origin = true;
        c.dl.origin = {m.strings[1],
                       m.strings[2],
                       static_cast<uint32_t>(m.ints[0]),
                       static_cast<uint32_t>(m.ints[1]),
                       static_cast<uint32_t>(m.ints[2]),
                       static_cast<uint32_t>(m.ints[3]),
                       static_cast<uint32_t>(m.ints[4])};
      }
      break;
    case svc::ge_sheet:  // the server's settings sheet, a part at a time (sheet.hpp)
      if (!m.ints.empty() && !m.strings.empty())
        ge::server::sheet_take(c.sheet, m.ints[0], m.strings[0]);
      break;
    case svc::serverinfo:  // one key changed (a match's `status`, a new limit)
      if (m.strings.size() == 2) {
        info_set(c.serverinfo, m.strings[0], m.strings[1], kServerInfoBytes);
        read_told_move(c);
      }
      break;
    case svc::disconnect: {
      // The server's reason, printed in the same packet as the drop ("Map model file does not
      // match"), else the drop alone.
      std::string why;
      for (size_t i = c.packet_prints; i < c.prints.size(); i++) why += c.prints[i];
      while (!why.empty() && (why.back() == '\n' || why.back() == ' ')) why.pop_back();
      for (char& ch : why) ch = ch == '\n' ? ' ' : ch;
      c.stage = ClientStage::dropped;
      c.map_refused = why.find("does not match (maps/") != std::string::npos;
      c.map_wanted = wanted_version(why);
      c.refused = why.empty() ? "disconnected by the server" : refusal_words(c, why);
      break;
    }
    default:
      break;
  }
}

void read_payload(QwClientEnd& c, const uint8_t* data, size_t size, size_t at) {
  c.packet_prints = c.prints.size();
  gn::Reader r = gn::make_reader(data, size);
  r.at = at;
  WireCtx ctx;
  std::vector<std::pair<size_t, size_t>> messages;  // each message's bytes, for a recording
  const uint8_t* kept = data;  // what a recording keeps: through the node, with the entities added
  size_t kept_size = size;
  const auto recorded = [&] {
    if (c.record) c.record->on_packet(*c.record, c.now, {kept, at}, {kept, kept_size}, messages);
    if (c.level_recorder)
      c.level_recorder->on_packet(*c.level_recorder, c.now, {kept, at}, {kept, kept_size},
                                  messages);
  };
  while (remaining(r) > 0 && c.stage != ClientStage::dropped) {
    const size_t from = r.at;
    const uint8_t id = r.data[r.at];
    c.svc_counts[id]++;
    if (id == svc::packetentities || id == svc::deltapacketentities) {
      r.at++;
      on_entities(c, r, id == svc::deltapacketentities);
      if (!c.error.empty()) return recorded();
      messages.emplace_back(from, r.at);
      continue;
    }
    ctx.ext = c.ext;
    ctx.chunked = c.ext.has(ExtFamily::x, kXChunkedDl);
    SvcMsg m;
    if (!read_svc(r, m, ctx, c.error)) return recorded();
    messages.emplace_back(from, r.at);
    if (m.id == svc::voice && !m.ints.empty() && m.ints[0] >= 0 && m.ints[0] < 32)
      c.voice_heard[m.ints[0]]++;
    apply(c, m);
  }
  end_stufftext(c);
  // Through the node the frame's entities and other players came on the snapshots: the recording
  // (and the window's view, which reads it live) gets them as the packet's playerinfo and full
  // entity list, as the classic road would have carried them.
  std::vector<uint8_t> with;
  if (c.native_ents.on && native_frame(c) && (c.record || c.level_recorder)) {
    with.assign(data, data + size);
    with.resize(size + kMaxMsgLen);
    gn::Writer w = gn::make_writer(with.data() + size, kMaxMsgLen);
    for (const PlayerState& p : c.native_ents.players) {
      gn::write_u8(w, svc::playerinfo);
      write_playerinfo(w, p, c.ext);
    }
    gn::write_u8(w, svc::packetentities);
    write_packet_entities(w, nullptr, c.ring[c.valid_frame & 63].ents, c.baselines, c.ext);
    if (!w.overflow) {
      with.resize(size + w.size);
      messages.emplace_back(size, with.size());
      kept = with.data();
      kept_size = with.size();
    }
  }
  recorded();
}

// The voice cut since the last tick (`samples` of it) and, while talking, sent as one message.
void speak(QwClientEnd& c, int samples) {
  const bool talking =
      c.cfg.live_mic ? c.mic_talking : c.cfg.talk != nullptr && c.cfg.talk(c.tick, c.cfg.seed);
  std::vector<float> said;  // the samples cut this tick
  voice_out_said(c.mic_in, c.speech, c.speech_at, c.cfg.live_mic, talking, samples, said);
  ClcMsg m;
  m.id = clc::voice;
  m.gen = kVoiceOpus << 4;
  const int frames = voice_out_cut(c.voice, said, talking, m.data, m.seq);
  if (frames == 0) return;
  c.voice_sent += frames;
  uint8_t buf[kMaxMsgLen];
  gn::Writer w = gn::make_writer(buf, sizeof buf);
  write_clc(w, m);
  if (w.overflow) return;
  // Unreliable, like a move: a frame late is a frame lost.
  c.voice_out.insert(c.voice_out.end(), buf, buf + w.size);
  if (c.record && c.playernum >= 0) c.record->on_own_voice(*c.record, c.playernum, m);
}

// From this machine: the loopback, or the client's own address (any port).
bool from_here(const gn::Address& a, const gn::Address& own) {
  if (a.family == own.family && std::memcmp(a.bytes, own.bytes, sizeof a.bytes) == 0) return true;
  if (a.family == gn::Family::ipv4) return a.bytes[0] == 127;
  if (a.family != gn::Family::ipv6) return false;
  for (int k = 0; k < 15; k++)
    if (a.bytes[k] != 0) return false;
  return a.bytes[15] == 1;
}

std::string trimmed(const std::string& s) {
  const size_t a = s.find_first_not_of(" \t\r\n");
  if (a == std::string::npos) return "";
  return s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

// A command packet ('B': a command, then an id) from a server browser on this machine: run only
// with the id `localid` holds (any, before the first accept); a wrong id clears `localid`.
void command_packet(QwClientEnd& c, const gn::Address& from, const uint8_t* data, size_t size) {
  c.oob_prints.push_back(gn::to_string(from) + ": client command\n");
  if (!from_here(from, c.transport->local)) {
    c.oob_prints.emplace_back("Command packet from remote host.  Ignored.\n");
    return;
  }
  gn::Reader r = gn::make_reader(data, size);
  r.at = 5;
  const std::string command = read_string(r);
  const std::string id = trimmed(read_string(r));
  const std::string bar(27, '=');
  if (!c.commands_unchecked) {
    if (c.localid.empty()) {
      c.oob_prints.push_back(bar +
                             "\nCommand packet received from local host, but no localid has "
                             "been set.  You may need to upgrade your server browser.\n" +
                             bar + "\n");
      return;
    }
    if (id != c.localid) {
      c.oob_prints.push_back(bar +
                             "\nInvalid localid on command packet received from local host. "
                             "\n|" +
                             id + "| != |" + c.localid +
                             "|\nYou may need to reload your server browser and QuakeWorld.\n" +
                             bar + "\n");
      c.localid.clear();
      c.localid_refused = true;
      return;
    }
  }
  c.local_commands.push_back(command);
}

void read_oob(QwClientEnd& c, const uint8_t* data, size_t size) {
  if (size == 1 && data[0] == 'l') return;
  if (size < 5) return;
  const char type = static_cast<char>(data[4]);
  // A download's chunk sent out of band: a print ('n') whose text starts `\chunk`, then the
  // download's number, the download message's id and its chunk. Never printed: one from an
  // earlier download (its number another) is dropped, so it never lands in this one's bytes.
  if (size > kChunkOobMin && type == 'n' && std::memcmp(data + 5, "\\chunk", 6) == 0) {
    gn::Reader r = gn::make_reader(data, size);
    r.at = 11;
    const int32_t number = read_long(r);
    if (number != c.dl.number || gn::read_u8(r) != svc::download) return;
    const int32_t chunk = read_long(r);
    const uint8_t* p = gn::read_view(r, kChunkBytes);
    c.chunks_oob++;
    if (p) download_chunk(c, chunk, p);
    return;
  }
  if (type == 'c' && c.stage == ClientStage::challenge) {
    gn::Reader r = gn::make_reader(data, size);
    r.at = 5;
    c.challenge = static_cast<int32_t>(std::atol(read_string(r).c_str()));
    bool native = false, sealed = false;  // the server has the native link (kMagicNative)
    uint64_t host_id = 0, tag = 0;
    while (remaining(r) >= 8) {
      const uint32_t magic = gn::read_u32(r), bits = gn::read_u32(r);
      ExtFamily f{};
      if (family_of_magic(magic, f)) c.offered[f] = bits;
      if (magic != kMagicNative) continue;
      native = (bits & kGeNative) != 0;
      sealed = (bits & kGeNativeSealed) != 0 && remaining(r) >= 16;
      if (sealed) {  // the host to ask our master for a token to, and the server's master
        host_id = gn::read_u64(r);
        tag = gn::read_u64(r);
      }
    }
    if (c.cfg.native && !c.tunnel && native && sealed && !c.join.waiting) {
      // A sealed node: the window's account asks for a token first (NativeJoin), then the node.
      c.join = NativeJoin{};
      c.join.waiting = true;
      c.join.host_id = host_id;
      c.join.tag = tag_text(tag);
      c.join.since = c.now;
      return;
    }
    if (c.cfg.native && !c.tunnel && native && !sealed) {
      // Our server: the handshake again through its node, which carries everything from now on.
      c.tunnel = std::make_unique<gn::Tunnel>();
      if (gn::tunnel_connect(*c.tunnel, *c.outer, c.server,
                             native_config(static_cast<uint64_t>(c.cfg.seed) * 2654435761u + 7u),
                             static_cast<int64_t>(c.now * 1e6))) {
        c.transport = &c.tunnel->inner;
        c.last_ask = -1;
        return;
      }
      c.tunnel.reset();
    }
    c.stage = ClientStage::connect;
    c.last_ask = c.now;
    send_connect(c);
  } else if (type == 'j' && c.stage == ClientStage::connect) {
    c.commands_unchecked = false;  // every later command packet needs the id
    c.stage = ClientStage::signon;
    c.connected_at = c.now;
    c.ch.trace = c.cfg.trace;
    channel_setup(c.ch, true, c.cfg.qport, c.now);
    c.ch.carried = c.tunnel != nullptr && !c.tunnel->failed;  // through the node: compact header
    channel_set_rate(c.ch, 0);
    client_command(c, "new");
  } else if (type == 'n' && c.stage == ClientStage::connect) {
    std::string text(reinterpret_cast<const char*>(data) + 5,
                     strnlen(reinterpret_cast<const char*>(data) + 5, size - 5));
    // A full server seating the client as a spectator says so and goes on to the accept.
    if (text.find("connecting as spectator") != std::string::npos) {
      c.oob_prints.push_back(std::move(text));
      return;
    }
    c.refused = std::move(text);
    c.stage = ClientStage::dropped;
  } else if (type == 'n') {  // after the connect: a remote console's answer
    c.oob_prints.emplace_back(reinterpret_cast<const char*>(data) + 5,
                              strnlen(reinterpret_cast<const char*>(data) + 5, size - 5));
  }
}

}  // namespace detail::qw_client

}  // namespace shooters_edge::net
