// The scripted Quake II client (q2_client.hpp): the signon as the server stuffs it, the
// payloads read as Quake II's recording, its voice, and the moves. The way in and downloads are
// in q2_client_connect.cpp.
//
// ge:summary The scripted Quake II client's steps: the stuffed signon, frames, moves
// ge:keywords q2-client q2_client_tick stufftext signon begin move ack-frame
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_net_test.cpp
#include "shooters_edge/games/q2/net/q2_client.hpp"

#include "shooters_edge/classic/recorded_start.hpp"
#include "shooters_edge/games/q2/client/q2_demo_hidden.hpp"
#include "shooters_edge/games/q2/net/q2_client_internal.hpp"

namespace shooters_edge::net {

using namespace detail::q2_client;

namespace detail::q2_client {

void run_stuffed(Q2ClientEnd& c) {
  for (const std::string& text : q2_demo(c).stuffed) {
    size_t from = 0;
    while (from < text.size()) {
      size_t end = text.find_first_of("\n;", from);
      if (end == std::string::npos) end = text.size();
      const std::string raw = text.substr(from, end - from);
      from = end + 1;
      if (raw.empty()) continue;
      if (c.stuffed.size() < kKept) c.stuffed.push_back(raw);
      if (c.cfg.stuff != nullptr && !ge::classic::stuff_allowed(*c.cfg.stuff, raw)) {
        if (std::string said = ge::classic::stuff_ignored_line(*c.cfg.stuff, raw); !said.empty())
          c.ignored.push_back(std::move(said));
        continue;
      }
      const std::string line = expand_settings(c, raw);  // as a console runs it
      const std::vector<std::string> w = q2_words(line);
      if (w.empty()) continue;
      if (w[0] == "set" && w.size() > 1) {  // the server's own settings (the forced reconnect)
        c.stuffed_set[w[1]] = w.size() > 2 ? w[2] : std::string();
        if (c.to_run.size() < kKept) c.to_run.push_back(raw);
      } else if (w[0] == "changing") {  // the level changes: the next `reconnect` follows
      } else if (w[0] == "cmd" && line.size() > 4) {
        q2_client_command(c, line.substr(4));
        c.signon_steps++;
      } else if (w[0] == "maprepo") {  // the server's map repositories, named before `precache`
        c.map_repo_named.clear();
        for (size_t i = 1; w.size() > 2 && i < w.size(); i++)
          c.map_repo_named += (i > 1 ? " " : "") + w[i];
        c.map_repo = c.cfg.fetch_map_repo ? c.map_repo_named : std::string();
      } else if (w[0] == "mappack") {  // the map's pack, named before `precache` (`ask_map_pack`)
        c.map_pack = w.size() > 1 && c.cfg.ask_map_pack ? w[1] : std::string();
      } else if (w[0] == "precache") {
        const std::string begin = "begin" + (w.size() > 1 ? " " + w[1] : std::string());
        if (c.cfg.fetch)
          start_fetch(c, begin);
        else
          q2_client_command(c, begin);
        c.no_footsteps_told = -1;  // told again with each `begin`
        q2_client_settings(c);
        c.signon_steps++;
      } else if (w[0] == "reconnect") {
        c.stage = ClientStage::signon;
        q2_client_command(c, "new");
      } else if (w[0] == "connect" && w.size() > 1) {  // sent elsewhere (sv_redirect)
        c.sent_on = w[1];
      } else if (c.to_run.size() < kKept) {  // the rest runs in the console as if typed
        c.to_run.push_back(raw);
      }
    }
  }
  q2_demo(c).stuffed.clear();
}

// The block just added to the stream read; false when it cannot be (the client is dropped).
bool read_block(Q2ClientEnd& c) {
  for (;;) {
    const cl::DemoRead got = cl::next_q2(q2_demo(c), c.error);
    if (got == cl::DemoRead::error) {
      c.stage = ClientStage::dropped;
      c.refused = "could not read the server: " + c.error;
      return false;
    }
    if (got == cl::DemoRead::end) return true;
    c.frames++;
    if (c.stage == ClientStage::signon) {
      c.stage = ClientStage::active;
      c.active_at = c.now;
    }
  }
}

// One payload as one block of the recording, then read.
void read_payload(Q2ClientEnd& c, const uint8_t* data, size_t size) {
  if (c.cfg.shownet > 0 && c.cfg.trace != nullptr && c.cfg.trace->print)
    c.cfg.trace->print(std::to_string(size));  // cl_shownet
  if (size == 0) return;                       // a keep-alive
  if (c.cfg.into != nullptr) {  // what the window was handed last frame is its, not this read's
    cl::DemoState& was = q2_demo(c).state;
    was.prints.clear();
    was.effects.clear();
    was.started.clear();
    was.stopped.clear();
    was.voice.clear();
    was.centre.clear();
  }
  const int levels = q2_demo(c).state.levels;
  const size_t block_at = c.level_record != nullptr ? c.level_record->size() : 0;
  std::vector<cl::DemoSpan> spans;  // the block's messages, for the recording
  // One block read, then recorded so that any Quake II client plays it (q2_demo_hidden.hpp).
  const auto keep = [&c, &spans](const uint8_t* bytes, size_t n) {
    if (c.native_ents.on) {  // the snapshot's entities into the block's frame
      server::Q2Wire& w = c.native_wire;
      w.opt.protocol = c.protocol == kQ2NetProtocol ? 34 : c.protocol;
      w.opt.ext = c.in.ext;
      w.slot = q2_demo(c).state.player;
      w.asked = {.recording = c.protocol != kQ2NetProtocol,
                 .no_footsteps = c.no_footsteps_told == 1};
      c.native_block.assign(bytes, bytes + n);
      if (q2_native_ents_splice(c.native_ents, w, c.native_block)) {
        bytes = c.native_block.data();
        n = c.native_block.size();
      }
    }
    const auto len = static_cast<uint32_t>(n);
    for (int k = 0; k < 4; k++) q2_demo(c).bytes.push_back(static_cast<uint8_t>(len >> (8 * k)));
    q2_demo(c).bytes.insert(q2_demo(c).bytes.end(), bytes, bytes + n);
    q2_demo(c).spans = c.level_record != nullptr ? &spans : nullptr;
    const bool read = read_block(c);
    q2_demo(c).spans = nullptr;
    if (read && c.level_record != nullptr) {
      cl::q2_shared_block({bytes, n}, spans, c.own_said, q2_demo(c).state.protocol,
                          *c.level_record);
      c.own_said.clear();
    }
    return read;
  };
  if (c.protocol == kQ2NetProtocol) {
    if (!keep(data, size)) return;
  } else {  // a later protocol's, as protocol 34's blocks (q2_proto_in.hpp)
    std::vector<std::vector<uint8_t>> blocks;
    if (!q2_proto_in(c.in, std::span<const uint8_t>(data, size), blocks, c.error)) {
      c.stage = ClientStage::dropped;
      c.refused = c.error;
      return;
    }
    if (c.in.has_server_data && c.in.protocol != c.protocol) {
      c.stage = ClientStage::dropped;
      c.refused = "Requested protocol version " + std::to_string(c.protocol) +
                  ", but server returned " + std::to_string(c.in.protocol) + ".";
      return;
    }
    for (std::string& line : std::exchange(c.in.warnings, {}))
      if (c.prints.size() < kKept) c.prints.push_back(std::move(line));
    q2_demo(c).strafe_hack = c.in.strafe_hack;
    for (const std::vector<uint8_t>& b : blocks)
      if (!keep(b.data(), b.size())) return;
  }
  if (q2_demo(c).state.levels != levels) {
    c.levels += q2_demo(c).state.levels - levels;
    c.level_from = block_at;          // a new level begins with this payload
    if (c.level_record != nullptr) {  // and says when
      client::q2_line_block(ge::classic::recorded_start_now(), *c.level_record);
    }
  }
  if (q2_demo(c).other_moves_read != c.moves_read) {
    c.moves_read = q2_demo(c).other_moves_read;
    c.moves_at = c.now;
  }
  cl::DemoState& st = q2_demo(c).state;
  for (const cl::DemoPrint& p : st.prints)
    if (c.prints.size() < kKept) c.prints.push_back(p.text);
  if (c.cfg.into != nullptr) {  // the window's: kept until it takes them, the read bytes dropped
    Q2News& n = c.news;
    n.prints.insert(n.prints.end(), st.prints.begin(), st.prints.end());
    n.effects.insert(n.effects.end(), st.effects.begin(), st.effects.end());
    n.started.insert(n.started.end(), st.started.begin(), st.started.end());
    n.stopped.insert(n.stopped.end(), st.stopped.begin(), st.stopped.end());
    n.voice.insert(n.voice.end(), st.voice.begin(), st.voice.end());
    if (!st.centre.empty()) n.centre = std::move(st.centre);
    st.centre.clear();
    cl::Demo& d = q2_demo(c);
    d.bytes.erase(d.bytes.begin(), d.bytes.begin() + static_cast<std::ptrdiff_t>(d.pos));
    d.pos = 0;
  }
  for (const cl::DemoVoice& v : st.voice)
    if (v.sender >= 0 && v.sender < 32) c.voice_heard[v.sender]++;
  q2_demo(c).state.voice.clear();
  if (q2_demo(c).voice_taken && !c.voice_on && c.cfg.voice) {  // heard from here on
    c.voice_on = true;
    q2_client_command(c, "unmuteall");
    const std::string want = c.voice_to.empty() ? c.cfg.voice_to : c.voice_to;
    c.voice_to.clear();
    if (!want.empty()) q2_voice_target(c, want);
  }
  std::string last_words;  // what came with this payload: the server's reason, when it ends us
  for (const cl::DemoPrint& p : st.prints) last_words += p.text;
  q2_demo(c).state.prints.clear();
  q2_demo(c).state.effects.clear();
  q2_demo(c).state.started.clear();
  q2_demo(c).state.stopped.clear();
  take_downloads(c);
  run_stuffed(c);
  if (q2_demo(c).reconnect) {  // the server restarted: a fresh connect
    q2_demo(c).reconnect = false;
    c.stage = ClientStage::challenge;
    c.last_ask = -1;
  }
  if (q2_demo(c).ended) {
    c.stage = ClientStage::dropped;
    for (char& ch : last_words) ch = ch == '\n' ? ' ' : ch;
    while (!last_words.empty() && last_words.back() == ' ') last_words.pop_back();
    if (c.refused.empty())
      c.refused = last_words.empty() ? "the server ended the connection" : last_words;
  }
}

// The voice cut since the last packet (`samples` of it) and, while talking, written after the
// move as one voice message (clc 83, net/voice_route.hpp).
void speak(Q2ClientEnd& c, gn::Writer& w, int samples) {
  if (!c.voice_on || !c.voice.encoder) return;
  const bool talking =
      c.cfg.live_mic ? c.mic_talking : c.cfg.talk != nullptr && c.cfg.talk(c.tick, c.cfg.seed);
  std::vector<float> said;
  voice_out_said(c.mic_in, c.speech, c.speech_at, c.cfg.live_mic, talking, samples, said);
  std::vector<uint8_t> frames;
  int seq = 0;
  const int n = voice_out_cut(c.voice, said, talking, frames, seq);
  if (n == 0 || frames.size() > kMostVoiceBytes) return;
  gn::write_u8(w, kClcGeVoice);
  gn::write_u8(w, static_cast<uint8_t>(cl::kVoiceOpus << 4));
  gn::write_u8(w, static_cast<uint8_t>(seq));
  gn::write_u16(w, static_cast<uint16_t>(frames.size()));
  gn::write_bytes(w, frames.data(), frames.size());
  c.voice_sent += n;
  // A `record` keeps your own voice too, as the server relays everyone else's (it echoes no
  // one's back to its talker), beside the next block, so the recording plays the whole talk.
  if (c.level_record != nullptr) {
    c.own_said.push_back(kSvcGeVoice);
    write_voice_down(c.own_said, q2_demo(c).state.player, cl::kVoiceOpus << 4, seq, frames);
  }
}

// 36's batched moves: whether a packet is due (`cl_maxpackets`'s gap, rounded down to a whole
// share of 100 ms, or reliable data waiting).
bool batch_due(const Q2ClientEnd& c) {
  if (c.cfg.maxpackets <= 0 || c.last_packet < 0 || c.voice_on ||
      channel_reliable_backlog(c.ch) > 0)
    return true;
  // cl_instantpacket: attack or use just pressed goes out at once.
  if (c.cfg.instantpacket && (c.cmds[2].buttons & 3 & ~c.cmds[1].buttons) != 0) return true;
  const int ms = 1000 / std::max(c.cfg.maxpackets, 10);
  const int gap = 100 / std::max(1, 100 / std::max(ms, 1));
  return (c.now - c.last_packet) * 1000.0 >= gap - 0.5;
}

void send_packet(Q2ClientEnd& c, int64_t now_us) {
  const bool active = c.stage == ClientStage::active;
  if (active && c.cfg.send_every > 1 && c.tick % c.cfg.send_every != 0) return;
  if (!active && channel_reliable_backlog(c.ch) == 0 && c.now - c.last_ask < kRetry) return;
  c.last_ask = c.now;
  uint8_t payload[kQ2Packet];
  gn::Writer w = gn::make_writer(payload, sizeof payload - kClientHeader);
  if (active) {
    sh::MoveCmd m = c.cfg.brain ? c.cfg.brain(c.tick) : sh::MoveCmd{};
    const double ms = c.last_tick < 0 ? 13 : (c.now - c.last_tick) * 1000.0;
    m.msec = static_cast<uint8_t>(std::clamp(ms, 1.0, 250.0));
    c.cmds[0] = c.cmds[1];
    c.cmds[1] = c.cmds[2];
    c.cmds[2] = q2_cmd(m);
    c.sent[c.made & 63] = m;
    c.made++;
    int32_t acked = q2_demo(c).last_frame;
    if (c.cfg.whole_every > 0 && c.now - c.last_whole >= c.cfg.whole_every) c.last_whole = c.now;
    // For 150 ms (past the server's next 10 Hz frame, whatever moves come between) no frame is
    // acknowledged, so the server's next one is whole.
    if (c.cfg.whole_every > 0 && c.now - c.last_whole < 0.15) acked = -1;
    if (c.cfg.nodelta) acked = -1;  // cl_nodelta: every frame asked for whole
    // Through the node (q2_native_ents.hpp) each move is an input of its own, under the sequence
    // of the classic packet it would have ridden, and the classic packet carries none. With
    // nothing else for it (no reliable message, no voice) the classic packet then goes at most
    // every kQ2QuietClassicS, its sequence spent here.
    const bool native = c.native_ents.on;
    if (native) {
      q2_native_ents_move(c.native_ents, {c.cmds[2], c.ch.outgoing_sequence, acked});
      c.moves++;
      if (c.classic_at >= 0 && c.now - c.classic_at < kQ2QuietClassicS && !c.voice_on &&
          channel_reliable_backlog(c.ch) == 0) {
        c.made_at[c.ch.outgoing_sequence & 63] = c.made;
        c.sent_at[c.ch.outgoing_sequence & 63] = c.now;
        c.ch.outgoing_sequence++;
        return;
      }
      c.classic_at = c.now;
    } else if (c.protocol == kQ2Protocol36 && c.cfg.batch) {
      c.batch_now.push_back(c.cmds[2]);
      if (!batch_due(c)) return;  // held for the next packet
      Q2Batch b;
      b.frame = acked;
      const size_t dup = static_cast<size_t>(std::clamp(c.cfg.packetdup, 0, 3));
      const size_t from = c.batch_sent.size() > dup ? c.batch_sent.size() - dup : 0;
      b.frames.assign(c.batch_sent.begin() + static_cast<std::ptrdiff_t>(from), c.batch_sent.end());
      b.frames.push_back(c.batch_now);
      bool full = false;
      for (const auto& f : b.frames) full = full || f.size() >= 32;
      if (!full) write_q2_batch(w, b);  // a frame of 32 moves or more: the packet goes without
      c.batch_sent.push_back(std::move(c.batch_now));
      c.batch_now.clear();
      if (c.batch_sent.size() > 3) c.batch_sent.erase(c.batch_sent.begin());
    } else if (c.protocol != kQ2NetProtocol) {
      write_q2_move_ext(w, c.protocol, c.in.minor, acked, c.cmds);
    } else {
      write_q2_move(w, acked, c.cmds, c.ch.outgoing_sequence);
    }
    if (!native) c.moves++;
    speak(c, w, m.msec * gn::kVoiceRate / 1000);
  }
  c.made_at[c.ch.outgoing_sequence & 63] = c.made;
  c.sent_at[c.ch.outgoing_sequence & 63] = c.now;
  c.last_packet = c.now;
  uint8_t out[kMaxPacket];
  const size_t n = channel_transmit(c.ch, payload, w.overflow ? 0 : w.size, c.now, out);
  gn::transport_send(*c.transport, c.server, out, n, now_us);
  c.bytes_out += static_cast<int64_t>(n);
}

}  // namespace detail::q2_client

namespace detail::q2_client {

// The node opened through the rendezvous by the listing's session (Q2ClientConfig::reach_session),
// with the token a sealed host wants; the game's transport is the tunnel's from then on.
bool open_reached(Q2ClientEnd& c, const gn::ConnectToken* token) {
  gn::ReachConfig rc;
  rc.rendezvous = c.cfg.rendezvous;
  rc.session = c.cfg.reach_session;
  rc.seed = static_cast<uint64_t>(c.cfg.seed) * 40503u + 5u;
  rc.sealed = token != nullptr;
  if (token != nullptr) rc.token = *token;
  c.tunnel = std::make_unique<gn::Tunnel>();
  if (!gn::tunnel_reach(*c.tunnel, *c.outer, c.server, rc,
                        native_config(static_cast<uint64_t>(c.cfg.seed) * 2654435761u + 11u),
                        static_cast<int64_t>(c.now * 1e6))) {
    c.tunnel.reset();
    return false;
  }
  c.transport = &c.tunnel->inner;
  return true;
}

}  // namespace detail::q2_client

void q2_client_start(Q2ClientEnd& c, gn::Transport& t, const gn::Address& server,
                     const Q2ClientConfig& cfg, double now) {
  c = Q2ClientEnd{};
  c.cfg = cfg;
  // The web downloads in Quake II's own terms: its folder, its address scheme, its kinds of file.
  c.cfg.http.base_folder = "baseq2";
  c.cfg.http.referer_scheme = "quake2";
  c.cfg.http.kinds = ge::classic::content::quake2_web_kinds();
  c.transport = &t;
  c.outer = &t;
  c.server = server;
  c.now = now;
  cl::q2_stream_begin(q2_demo(c));
  if (cfg.voice) {
    voice_out_open(c.voice);
    if (!cfg.live_mic)
      c.speech = cfg.speech ? *cfg.speech
                            : gn::voice_trial_speech(static_cast<uint32_t>(cfg.seed) * 7919u + 17u,
                                                     6.0, 100.0 + 25.0 * (cfg.seed % 5));
  }
  if (!cfg.via.empty()) {
    std::vector<gn::Address> chain = cfg.via;
    chain.push_back(server);
    ge::forward::dial_start(c.dial, chain, static_cast<uint64_t>(cfg.seed) * 7919u + cfg.qport,
                            static_cast<int64_t>(now * 1e6));
    c.dialing = true;
  } else if (cfg.native && cfg.reach_session != 0 && cfg.rendezvous.family != gn::Family::none) {
    if (cfg.reach_host != 0) {  // a sealed node: the window's account buys the token first
      c.join.waiting = true;
      c.join.host_id = cfg.reach_host;
      c.join.tag = tag_text(cfg.reach_tag);
      c.join.since = now;
    } else {
      open_reached(c, nullptr);
    }
  }
}

void q2_voice_target(Q2ClientEnd& c, const std::string& word) {
  if (word.empty() || word == c.voice_to) return;
  c.voice_to = word;
  if (c.voice_on) q2_client_command(c, "voicetarg " + word);
}

std::string q2_weapon_command(int impulse) {
  if (impulse == 10) return "weapnext";
  if (impulse == 12) return "weapprev";
  if (impulse < 1 || impulse > 9) return {};
  return std::string("use ") + server::kSqWeapons[static_cast<size_t>(impulse - 1)].name;
}

void q2_client_command(Q2ClientEnd& c, const std::string& line) {
  // A weapon change, kept for the weapon prediction: its command word, then a weapon's name.
  const std::string_view l(line);
  const size_t cut = l.find(' ');
  const std::string_view word = l.substr(0, cut);
  Q2ClientEnd::WeaponAsk ask;
  ask.move = c.made;
  ask.kind = word == "use" ? 0 : word == "weapnext" ? 1 : word == "weapprev" ? 2 : 3;
  if (ask.kind == 0 && cut != std::string_view::npos) {
    std::string_view name = l.substr(cut + 1);
    while (!name.empty() && (name.back() == '\n' || name.back() == ' ')) name.remove_suffix(1);
    const int w = server::sq_weapon_named(name);
    ask.weapon = static_cast<int16_t>(w);
    if (w >= 0) c.weapon_asks[c.weapon_asked++ & 7] = ask;
  } else if (ask.kind > 0 && word == (ask.kind == 1   ? "weapnext"
                                      : ask.kind == 2 ? "weapprev"
                                                      : "weaplast")) {
    c.weapon_asks[c.weapon_asked++ & 7] = ask;
  }
  std::vector<uint8_t> b = {kClcStringCmd};
  b.insert(b.end(), line.begin(), line.end());
  b.push_back(0);
  channel_reliable(c.ch, b.data(), b.size());
}

void q2_client_settings(Q2ClientEnd& c) {
  if (c.protocol != kQ2Protocol36) return;
  if (c.stage != ClientStage::signon && c.stage != ClientStage::active) return;
  const int nf = c.cfg.no_footsteps ? 1 : 0;
  if (nf == c.no_footsteps_told) return;
  c.no_footsteps_told = nf;
  send_setting(c, kQ2SetNoFootsteps, nf);
}

void q2_client_userinfo(Q2ClientEnd& c) {
  const std::string u = userinfo_of(c);
  std::vector<uint8_t> b = {kClcUserInfo};
  b.insert(b.end(), u.begin(), u.end());
  b.push_back(0);
  channel_reliable(c.ch, b.data(), b.size());
}

namespace detail::q2_client {}  // namespace detail::q2_client

void q2_client_tick(Q2ClientEnd& c, int64_t now_us) {
  gn::Tunnel* const tunnel = c.tunnel.get();  // a redirect may end it within the tick
  if (tunnel != nullptr) {
    gn::tunnel_update(*tunnel, now_us);
    if (!c.native_ents.on && gn::tunnel_joined(*tunnel))
      q2_native_ents_join(c.native_ents, *tunnel->node, tunnel->server_peer);
    q2_native_ents_tick(c.native_ents);
  }
  tick_body(c, now_us);
  if (c.tunnel != nullptr && c.tunnel.get() == tunnel) gn::tunnel_flush(*c.tunnel, now_us);
}

namespace detail::q2_client {

void tick_body(Q2ClientEnd& c, int64_t now_us) {
  c.now = static_cast<double>(now_us) / 1e6;
  c.tick++;
  gn::transport_pump(*c.transport, now_us);
  uint8_t buf[gn::kMaxDatagram];
  gn::Address from;
  for (;;) {
    const int n = gn::transport_receive(*c.transport, buf, sizeof buf, from, now_us);
    if (n <= 0) break;
    const auto size = static_cast<size_t>(n);
    c.datagrams_in++;
    c.bytes_in += n;
    if (!c.cfg.via.empty() && ge::forward::dial_read(c.dial, buf, size, from, now_us)) continue;
    if (c.dialing || from != c.server || c.stage == ClientStage::dropped) continue;
    if (is_out_of_band(buf, size)) {
      read_oob(c, buf, size);
      continue;
    }
    if (c.stage != ClientStage::signon && c.stage != ClientStage::active) continue;
    std::span<const uint8_t> payload;
    if (!channel_read(c.ch, buf, size, c.now, payload)) continue;
    if (c.stage == ClientStage::active && c.moves > 0)
      c.latency = c.now - c.sent_at[c.ch.incoming_acknowledged & 63];
    q2_demo(c).state.q2_held_back = 0;
    read_payload(c, payload.data(), payload.size());
    ge::hud::net_choked(c.net, q2_demo(c).state.q2_held_back);
    ge::hud::net_lost(c.net, c.ch.last_drop);  // the lag graph's (scr_lag_draw) and scr_netgraph's
    ge::hud::net_arrived(c.net,
                         c.stage == ClientStage::active && c.moves > 0 ? c.latency * 1e3 : -1);
  }
  if (!c.sent_on.empty()) {  // a server sent it elsewhere: the handshake again, there
    gn::Address to;
    const int sent = c.redirects + 1;
    if (sent > 3 || !gn::parse_address(c.sent_on, to)) {
      c.stage = ClientStage::dropped;
      c.refused = sent > 3 ? "sent from server to server too many times"
                           : "sent to an address that cannot be read: " + c.sent_on;
      c.sent_on.clear();
    } else {
      const Q2ClientConfig cfg = c.cfg;
      // The settings the server stuffed go along: a forced reconnect's are what it asks back.
      std::map<std::string, std::string> kept = std::move(c.stuffed_set);
      gn::Transport& outer = *c.outer;  // the tunnel, if any, ends with the old server
      q2_client_start(c, outer, to, cfg, c.now);
      c.stuffed_set = std::move(kept);
      c.redirects = sent;
      return;
    }
  }
  if (!c.cfg.via.empty()) {
    ge::forward::dial_update(c.dial, *c.transport, now_us);
    if (c.dialing && c.dial.state == ge::forward::DialState::routed) {
      c.dialing = false;
      c.server = c.dial.first;  // the game's handshake goes to the first hop
    } else if (c.dialing && (c.dial.state == ge::forward::DialState::refused ||
                             c.dial.state == ge::forward::DialState::timed_out)) {
      c.dialing = false;
      c.stage = ClientStage::dropped;
      c.refused = "the route through the forwarders failed: " + c.dial.why;
    }
    if (c.dialing) {
      c.last_tick = c.now;
      return;
    }
  }
  if (wd::web_busy(c.http)) step_http(c);
  if (c.repo.state == ge::shooter::MapRepoState::running &&
      ge::shooter::map_repo_step(c.repo, c.now))
    take_map_repo(c);
  // A connected server that has gone quiet: given up, so the game can say so and leave.
  if ((c.stage == ClientStage::signon || c.stage == ClientStage::active) && c.cfg.timeout > 0 &&
      c.now - c.ch.last_received > c.cfg.timeout) {
    c.stage = ClientStage::dropped;
    c.refused = "the server stopped answering";
  }
  // A match behind a router the rendezvous could not get us through: its listed address answers
  // no stranger, so asking it again would only wait forever.
  if (c.cfg.reach_session != 0 && c.tunnel && c.tunnel->failed && c.tunnel->reach &&
      (c.stage == ClientStage::challenge || c.stage == ClientStage::connect)) {
    c.stage = ClientStage::dropped;
    c.refused = reach_refusal(c.tunnel->reach->why);
  }
  switch (c.stage) {
    case ClientStage::challenge:
      if (c.join.waiting && c.cfg.reach_session != 0) {  // a listing's node: token, or without
        if (c.join.have || c.join.skip || c.now - c.join.since >= kTokenWait_s) {
          c.join.waiting = false;
          if (!open_reached(c, c.join.have ? &c.join.token : nullptr)) {
            c.stage = ClientStage::dropped;
            c.refused = "could not get through to the match's router";
          }
          c.last_ask = -1;
        }
        break;
      }
      if (c.join.waiting) {  // a sealed offer: the token, or the classic way without one
        if (c.join.have) {
          c.join.waiting = false;
          c.tunnel = std::make_unique<gn::Tunnel>();
          if (gn::tunnel_connect(
                  *c.tunnel, *c.outer, c.server,
                  native_config(static_cast<uint64_t>(c.cfg.seed) * 2654435761u + 11u),
                  static_cast<int64_t>(c.now * 1e6), &c.join.token)) {
            c.transport = &c.tunnel->inner;
            c.last_ask = -1;
            break;
          }
          c.tunnel.reset();
        } else if (!c.join.skip && c.now - c.join.since < kTokenWait_s) {
          break;
        }
        c.join.waiting = false;
        c.join.plain = true;
        c.last_ask = -1;
      }
      if (c.last_ask < 0 || c.now - c.last_ask >= kRetry) {
        c.last_ask = c.now;
        send_oob(c, c.cfg.native && c.cfg.via.empty() && !c.tunnel && !c.join.plain
                        ? "getchallenge native " + std::to_string(kNativeVersion) + "\n"
                        : std::string("getchallenge\n"));
      }
      break;
    case ClientStage::connect:
      if (c.now - c.last_ask >= kRetry) {
        c.last_ask = c.now;
        send_connect(c);
      }
      break;
    case ClientStage::signon:
    case ClientStage::active:
      if (c.stage == ClientStage::active && c.cfg.status_every > 0 &&
          c.now - c.status_asked >= c.cfg.status_every) {
        c.status_asked = c.now;
        send_oob(c, "status\n");
      }
      send_packet(c, now_us);
      break;
    case ClientStage::dropped:
      break;
  }
  c.last_tick = c.now;
}

}  // namespace detail::q2_client

std::string q2_download(Q2ClientEnd& c, const std::string& file) {
  if (file.size() > 63) return "File name too long";
  std::string path = file;
  for (char& ch : path) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  for (char& ch : path)
    if (ch == '\\') ch = '/';
  const auto name_char = [](char ch) {
    return std::isalnum(static_cast<unsigned char>(ch)) != 0 || ch == '_' || ch == '-';
  };
  static constexpr const char* kKinds[] = {"bsp", "dm2", "ent", "jpg", "loc", "md2", "md3", "ogg",
                                           "pcx", "png", "sp2", "tga", "txt", "wal", "wav"};
  const size_t dot = path.rfind('.');
  const std::string kind = dot == std::string::npos ? std::string() : path.substr(dot + 1);
  const bool known = std::any_of(std::begin(kKinds), std::end(kKinds),
                                 [&kind](const char* k) { return kind == k; });
  if (path.empty() || !name_char(path.front()) || !name_char(path.back()) ||
      path.find("..") != std::string::npos || path.find('/') == std::string::npos || !known ||
      path.find("//") != std::string::npos)
    return "Invalid quake path";
  if (!lacks(c, path) || path == c.fetching ||
      std::find(c.fetch_queue.begin(), c.fetch_queue.end(), path) != c.fetch_queue.end())
    return "File exists";
  if (path.rfind("save/", 0) == 0 || path.rfind("music/", 0) == 0 || path.rfind("video/", 0) == 0)
    return "Operation not permitted";
  c.fetch_queue.push_back(path);
  if (c.fetching.empty()) next_fetch(c);
  return {};
}

void q2_client_stop(Q2ClientEnd& c) {
  wd::web_stop(c.http);
  // The player's own copies read again.
  for (const std::string& map : std::exchange(c.versions_drawn, {})) c.cfg.use_map(map, "");
  if (c.stage == ClientStage::signon || c.stage == ClientStage::active) {
    const uint8_t bye[] = {kClcStringCmd, 'd', 'i', 's', 'c', 'o', 'n', 'n', 'e', 'c', 't', 0};
    for (int k = 0; k < 3; k++) {
      uint8_t out[kMaxPacket];
      const size_t n = channel_transmit(c.ch, bye, sizeof bye, c.now, out);
      send_raw(c, out, n);
    }
    // Through the native link the goodbye waits for its node's next flush, and no tick follows.
    if (c.tunnel) gn::tunnel_flush(*c.tunnel, static_cast<int64_t>(c.now * 1e6));
    c.stage = ClientStage::dropped;
    if (c.refused.empty()) c.refused = "left";
  }
  if (c.recording) {
    for (int k = 0; k < 4; k++) q2_demo(c).bytes.push_back(0xFF);
    c.recording = false;
  }
}

}  // namespace shooters_edge::net
