// The network's cvars bound to a ReplicateConfig (net/net_cvars.hpp).
//
// ge:summary The network's cvars bound to the replication config, and cl_interp to ticks
// ge:keywords net cvars sv_fps bind replicate config
// ge:skill net
// ge:test tests/net_cvars_test.cpp
#include "net/net_cvars.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace ge::net {

namespace con = ge::console;

void add_net_cvars(con::Cvars& v, NetCvars& n) {
  ReplicateConfig& k = *n.config;
  constexpr uint32_t kServerRule = con::kServer | con::kServerInfo;
  constexpr uint32_t kPlayer = con::kArchive | con::kUserInfo;
  // The fallbacks are the config's own values as the game made it, so a game's genre defaults
  // stand until a cfg says otherwise.
  const std::string fps = std::to_string(k.tick_hz);
  const std::string mur = std::to_string(k.max_update_rate);
  const std::string mr = std::to_string(k.max_rate);
  const std::string ur = std::to_string(k.update_rate);
  const std::string cr = std::to_string(k.cmd_rate);
  const std::string r = std::to_string(k.rate);
  const std::string ts = k.sync ? "1" : "0";
  const std::string sm = k.spring && k.cubic ? "1" : "0";
  const std::string ex = std::to_string(k.extrapolate_s);
  const std::string in = std::to_string(n.interp_s);
  const std::string cb = std::to_string(k.redundancy);
  const std::string pw = std::to_string(k.predict_radius);
  const std::string pm = std::to_string(k.predict_max_s);
  const std::string rw = std::to_string(k.rewind_max_s);
  v.bind({.name = "sv_fps",
          .fallback = fps,
          .flags = kServerRule | con::kLatch,
          .help = "the simulation's ticks a second, Hz (a new map or a restart)",
          .kind = con::CvarKind::integer,
          .min = 10,
          .max = 240},
         &k.tick_hz);
  v.bind(
      {.name = "sv_rewindmax",
       .fallback = rw,
       .flags = kServerRule,
       .help = "the furthest back a hit is judged, s: a shot drawn earlier is refused (0: no cap)",
       .min = 0,
       .max = 1},
      &k.rewind_max_s);
  v.bind({.name = "sv_maxupdaterate",
          .fallback = mur,
          .flags = kServerRule,
          .help = "the most snapshots a second any client is sent (0: no cap)",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 240},
         &k.max_update_rate);
  v.bind({.name = "sv_maxrate",
          .fallback = mr,
          .flags = kServerRule,
          .help = "the most snapshot bytes a second any client is sent (0: no cap)",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 1e8},
         &k.max_rate);
  // The META-CVAR over the settings above (console/cvar.hpp § META-CVARS): one switch for a
  // modern server, each member still the cfg's when a cfg set it.
  v.add({.name = "sv_modern",
         .fallback = "0",
         .flags = kServerRule,
         .help = "One switch for a modern server's network: a faster tick, every tick sent, a "
                 "shorter rewind.",
         .kind = con::CvarKind::integer,
         .min = 0,
         .max = 2,
         .values = "0: each setting as the cfgs and the game say (the default); 1: modern, "
                   "sv_fps 120, sv_maxupdaterate 120, sv_rewindmax 0.2; 2: modern on a LAN, "
                   "level 1 with no byte cap and a 0.1 s rewind"});
  std::string error;
  v.add_meta("sv_modern",
             {{"0", {}},
              {"1", {{"sv_fps", "120"}, {"sv_maxupdaterate", "120"}, {"sv_rewindmax", "0.2"}}},
              {"2", {{"sv_modern", "1"}, {"sv_maxrate", "0"}, {"sv_rewindmax", "0.1"}}}},
             error);
  v.bind({.name = "cl_updaterate",
          .fallback = ur,
          .flags = kPlayer,
          .help = "the snapshots a second this client asks for (0: the server's)",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 240},
         &k.update_rate);
  v.bind({.name = "cl_cmdrate",
          .fallback = cr,
          .flags = kPlayer,
          .help = "the input messages a second this client sends (0: one a tick)",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 240},
         &k.cmd_rate);
  v.bind({.name = "rate",
          .fallback = r,
          .flags = kPlayer,
          .help = "the snapshot bytes a second this client takes (0: no cap)",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 1e8,
          .related = "cl_c2spps"},
         &k.rate);
  v.bind({.name = "cl_timesync",
          .fallback = ts,
          .flags = kPlayer,
          .help = "keep this client's clock just ahead of the server and the view delay adaptive",
          .kind = con::CvarKind::boolean},
         &k.sync);
  v.bind({.name = "cl_smooth",
          .fallback = sm,
          .flags = kPlayer,
          .help = "corrections through a spring and the others on curves (0: decay and lines)",
          .kind = con::CvarKind::boolean},
         &k.spring);
  v.bind({.name = "cl_extrapolate",
          .fallback = ex,
          .flags = kPlayer,
          .help = "the most the others are carried past the newest snapshot, s (0: held)",
          .min = 0,
          .max = 1},
         &k.extrapolate_s);
  v.bind({.name = "cl_interp",
          .fallback = in,
          .flags = kPlayer,
          .help = "how far behind the newest snapshot the others are drawn without time sync, s",
          .min = 0,
          .max = 1},
         &n.interp_s);
  v.bind({.name = "cl_cmdbackup",
          .fallback = cb,
          .flags = kPlayer,
          .help = "inputs repeated in every input message, so a lost one is carried by the next",
          .kind = con::CvarKind::integer,
          .min = 1,
          .max = 32},
         &k.redundancy);
  v.bind({.name = "cl_predictworld",
          .fallback = pw,
          .flags = kPlayer,
          .help = "the other players within this many metres predicted beside this one (0: none)",
          .min = 0,
          .max = 1000},
         &k.predict_radius);
  v.bind({.name = "cl_predictmax",
          .fallback = pm,
          .flags = kPlayer,
          .help = "the longest replay the others are predicted over, s (0: no limit)",
          .min = 0,
          .max = 1},
         &k.predict_max_s);
}

void add_voice_cvars(con::Cvars& v, VoiceCvars& out) {
  VoiceConfig& k = *out.config;
  out.mode = static_cast<int>(k.mode);
  out.jitter_s = k.jitter_max * 0.02;
  v.bind({.name = "voice_mode",
          .fallback = std::to_string(out.mode),
          .flags = con::kArchive,
          .help = "when this player's microphone is sent: 0 while the talk key is held, 1 when "
                  "they speak, 2 always",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 2},
         &out.mode);
  v.bind(
      {.name = "voice_threshold",
       .fallback = std::to_string(k.open_db),
       .flags = con::kArchive,
       .help = "voice_mode 1: how loud speech must be to be sent, dBFS (raise it in a noisy room)",
       .min = -80,
       .max = 0},
      &k.open_db);
  v.bind({.name = "voice_hangover",
          .fallback = std::to_string(k.hangover_s),
          .flags = con::kArchive,
          .help = "voice_mode 1: how long the microphone stays open after speech falls, s",
          .min = 0,
          .max = 2},
         &k.hangover_s);
  v.bind({.name = "voice_bitrate",
          .fallback = std::to_string(k.codec.bitrate),
          .flags = con::kArchive,
          .help = "the bits a second this player's voice is sent at (8000 to 80000)",
          .kind = con::CvarKind::integer,
          .min = 8000,
          .max = 80000},
         &k.codec.bitrate);
  v.bind({.name = "voice_fec",
          .fallback = k.codec.fec ? "1" : "0",
          .flags = con::kArchive,
          .help = "each voice frame carries a copy of the one before, so a lost one is rebuilt",
          .kind = con::CvarKind::boolean},
         &k.codec.fec);
  v.bind({.name = "voice_loss",
          .fallback = std::to_string(k.codec.loss_percent),
          .flags = con::kArchive,
          .help = "the packet loss the voice's FEC is sized for, %",
          .kind = con::CvarKind::integer,
          .min = 0,
          .max = 50},
         &k.codec.loss_percent);
  v.bind({.name = "voice_jitter",
          .fallback = std::to_string(out.jitter_s),
          .flags = con::kArchive,
          .help = "the longest a voice is held back to ride out a jittery link, s",
          .min = 0.02,
          .max = 0.64},
         &out.jitter_s);
  v.bind({.name = "voice_volume",
          .fallback = std::to_string(k.volume),
          .flags = con::kArchive,
          .help = "every other player's voice, 0 to 2 (0: hear no one)",
          .min = 0,
          .max = 2},
         &k.volume);
}

void add_voice_server_cvars(con::Cvars& v, VoiceConfig& k) {
  v.bind({.name = "sv_voiceflood",
          .fallback = std::to_string(k.flood_burst),
          .flags = con::kServer,
          .help = "the voice frames a talker may send at once before the server refuses them (one "
                  "more every 20 ms)",
          .kind = con::CvarKind::integer,
          .min = 1,
          .max = 100},
         &k.flood_burst);
}

void voice_cvars_apply(VoiceCvars& v) {
  VoiceConfig& k = *v.config;
  k.mode = static_cast<VoiceMode>(std::clamp(v.mode, 0, 2));
  k.jitter_max = std::clamp(static_cast<int>(std::lround(v.jitter_s / 0.02)), 1, kVoiceSlots / 2);
  k.jitter_min = std::min(k.jitter_min, k.jitter_max);
  k.jitter_start = std::min(k.jitter_start, k.jitter_max);
}

void net_cvars_apply(NetCvars& n) {
  ReplicateConfig& k = *n.config;
  k.cubic = k.spring;  // cl_smooth sets both
  k.interp_ticks = std::max(0, static_cast<int>(std::lround(n.interp_s * k.tick_hz)));
}

void add_fake_link_cvars(con::Cvars& v, FakeLinkCvars& f) {
  v.bind({.name = "net_fakeloss",
          .fallback = "0",
          .flags = con::kCheat,
          .help = "a share of the packets this end sends dropped, to try a game on a bad line (a "
                  "cheat: needs sv_cheats 1), %",
          .min = 0,
          .max = 100},
         &f.loss_pct);
  v.bind({.name = "net_fakelag",
          .fallback = "0",
          .flags = con::kCheat,
          .help = "a delay added to every packet this end sends, to try a game far from its server "
                  "(a cheat: needs sv_cheats 1), ms",
          .min = 0,
          .max = 2000},
         &f.lag_ms);
  v.bind({.name = "net_fakejitter",
          .fallback = "0",
          .flags = con::kCheat,
          .help = "a further delay drawn for each packet this end sends, up to this, to try a game "
                  "on a jittery line (a cheat: needs sv_cheats 1), ms",
          .min = 0,
          .max = 1000},
         &f.jitter_ms);
}

bool fake_link_follow(Transport& t, FakeLink& link, const FakeLinkCvars& want,
                      FakeLinkCvars& applied, uint64_t seed) {
  if (want.loss_pct == applied.loss_pct && want.lag_ms == applied.lag_ms &&
      want.jitter_ms == applied.jitter_ms)
    return false;
  applied = want;
  LinkConditions c;
  c.latency_ms = want.lag_ms;
  c.jitter_ms = want.jitter_ms;
  c.loss = want.loss_pct / 100;
  const bool none = want.loss_pct <= 0 && want.lag_ms <= 0 && want.jitter_ms <= 0;
  transport_fake(t, none ? nullptr : &link, c, seed);
  return true;
}

}  // namespace ge::net
