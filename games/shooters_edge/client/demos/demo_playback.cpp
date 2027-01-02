// A demo watched like a video (demo_playback.hpp): the commands, the keys and the bar.
//
// ge:summary The demo's playback controls: console commands, keys, the bar's pointer, the seek
// ge:keywords cl_demopos demo playback keys pointer seek skip jump speed pause markers parse_clock
// ge:skill shooter replay ui
// ge:test tests/shooters_edge_demo_highlights_test.cpp
#include "shooters_edge/client/demos/demo_playback.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <utility>

#include "console/clock_macros.hpp"
#include "hud/keys_overlay.hpp"
#include "replay/keys_trail.hpp"
#include "replay/viewer_words.hpp"
#include "shooters_edge/client/chat/team_chat.hpp"
#include "shooters_edge/client/demos/demo_commands.hpp"
#include "shooters_edge/client/demos/demo_eyes.hpp"
#include "shooters_edge/client/demos/demo_highlights.hpp"
#include "shooters_edge/client/demos/demo_info.hpp"
#include "shooters_edge/client/demos/demo_matches.hpp"
#include "shooters_edge/client/demos/demo_upright.hpp"
#include "shooters_edge/client/demos/packing_fetch.hpp"
#include "shooters_edge/client/window/args.hpp"
#include "shooters_edge/client/window/cvar_layers.hpp"
#include "shooters_edge/hud/layout.hpp"

namespace shooters_edge::client {

namespace {

namespace gr = ge::replay;
namespace gu = ge::ui;
// The keys by their USB HID scancode (the platform's key numbers).
constexpr int kKeyJ = 13, kKeyK = 14, kKeyL = 15, kKeyN = 17, kKeyP = 19, kKeySpace = 44;
constexpr uint16_t kKeyB = 5, kKeyR = 21, kKeyS = 22;
constexpr int kKeyU = 24, kKeyV = 25;
constexpr int kKeyHome = 74, kKeyPageUp = 75, kKeyEnd = 77, kKeyPageDown = 78, kKeyRight = 79;
constexpr int kKeyLeft = 80, kKeyDown = 81, kKeyUp = 82;

gu::Color color_of(uint32_t rgba) {
  return {static_cast<float>(rgba >> 24 & 0xff) / 255.0f,
          static_cast<float>(rgba >> 16 & 0xff) / 255.0f,
          static_cast<float>(rgba >> 8 & 0xff) / 255.0f, static_cast<float>(rgba & 0xff) / 255.0f};
}

// Quake II's `scr_demobar` (q2_view.hpp's Q2Screen::demo_bar, in its layer alone): 0 no bar, 1
// the bar always with the share played, 2 also the clock; -1 while another game is loaded.
int game_bar(const DemoPlayback& p) {
  const ge::console::Cvar* c = p.hooks ? p.hooks->cvars().find("scr_demobar") : nullptr;
  return c ? static_cast<int>(c->number) : -1;
}

// The bar's mode by `demo_bar`'s numbers: Quake II's `scr_demobar` shows it always or never.
int bar_mode(const DemoPlayback& p) {
  const int g = game_bar(p);
  return g < 0 ? p.bar : (g == 0 ? 0 : 2);
}

// The highlights and markers for the player the view rides, when that changed.
void mark(DemoPlayback& p, const Timedemo& t) {
  const int subject = t.demo.state.format == DemoFormat::single ? -1 : t.demo.state.player;
  if (subject == p.marked_for) return;
  p.marked_for = subject;
  p.highlights = demo_highlights(p.scan, subject);
  p.markers.clear();
  for (const gr::Highlight& h : p.highlights.list) {
    const gr::HighlightKind* k = gr::kind_of(demo_kinds(), h.kind);
    p.markers.push_back({h.at_s, h.from_s, h.to_s, color_of(k ? k->rgba : ~0u), h.text});
  }
}

// The next speed along kDemoSpeeds from `now` (dir > 0 faster), held at the ends.
double step_speed(double now, int dir) {
  if (dir > 0) {
    for (double s : kDemoSpeeds)
      if (s > now + 1e-9) return s;
    return kDemoSpeeds.back();
  }
  for (size_t i = kDemoSpeeds.size(); i-- > 0;)
    if (kDemoSpeeds[i] < now - 1e-9) return kDemoSpeeds[i];
  return kDemoSpeeds.front();
}

// Autotrack and the top fragger: the slot the view rides.
void follow(DemoPlayback& p, Timedemo& t, std::vector<std::string>& say) {
  const DemoState& s = t.demo.state;
  const bool action = follows_action(p, s);
  if ((!action && p.hightrack == 0) || s.format == DemoFormat::single) return;
  if (action) {
    if (p.plan_state == 0) {
      std::string why;
      p.plan_state = autotrack_plan(t.start, p.scan, {}, p.plan, why) ? 1 : -1;
      if (p.plan_state < 0) say.push_back("autotrack: " + why);
    }
    const int slot = p.plan_state > 0 ? autotrack_at(p.plan, t.timeline.t) : -1;
    if (slot >= 0) t.demo.track = slot;
    if (p.plan_state > 0) return;
  }
  if (p.hightrack == 0) return;
  const int slot = high_track_slot(s, s.player);
  if (slot >= 0) t.demo.track = slot;
}

}  // namespace

// Said once when `demo_keys` is on and the recording has none.
constexpr const char* kNoKeys =
    "This recording keeps no player's keys: only a player's own recording and a server's "
    "recording with sv_demo_inputs 1 have them.";

bool follows_action(const DemoPlayback& p, const DemoState& s) {
  if (p.autotrack != 0) return true;
  if (!p.replays.live || p.hightrack != 0 || s.format != DemoFormat::multiview) return false;
  const size_t picked = static_cast<size_t>(p.track);
  return p.track < 0 || picked >= s.names.size() || s.names[picked].empty();
}

void playback_follow(DemoPlayback& p, Timedemo& t, std::vector<std::string>& say) {
  if (!p.replays.away && !replay_on(p.replays)) follow(p, t, say);  // the replay's camera first
  if (p.overlays.settings.keys != 0 &&
      p.keys_state == 0) {  // the keys read off the recording, once
    std::string why = kNoKeys;
    p.keys_read = t.start.keys;
    if (p.keys_read == nullptr && t.start.state.format == DemoFormat::client)
      if (auto own = ge::replay::find_input(t.start.bytes, recording_input(kNoKeys), why))
        p.keys_read = std::make_shared<const ge::replay::InputTrack>(std::move(*own));
    p.keys_state = p.keys_read != nullptr ? 1 : -1;
    if (p.keys_read == nullptr) say.push_back(std::move(why));
  }
}

int high_track_slot(const DemoState& s, int riding) {
  const auto playing = [&s](int i) {
    const size_t k = static_cast<size_t>(i);
    return i >= 0 && k < s.players.size() && k < s.frags.size() && !s.names[k].empty() &&
           !s.spectator[k];
  };
  int best = -1;
  for (int i = 0; i < static_cast<int>(std::min(s.players.size(), s.frags.size())); i++)
    if (playing(i) &&
        (best < 0 || s.frags[static_cast<size_t>(i)] > s.frags[static_cast<size_t>(best)]))
      best = i;
  if (best < 0) return -1;
  if (playing(riding) && s.frags[static_cast<size_t>(riding)] >= s.frags[static_cast<size_t>(best)])
    return riding;
  return best;
}

float hud_inset(std::span<const ge::hud::Placed> placed, int height) {
  const float h = static_cast<float>(height);
  float top = h;
  for (const ge::hud::Placed& b : placed)
    if (b.rect.y > h * 2 / 3 && b.rect.h > 0) top = std::min(top, b.rect.y);
  return h - top;
}

double playback_fx_step(DemoPlayback& p, bool demo, double dt) {
  const double step = p.held                  ? 0
                      : p.replays.played >= 0 ? p.replays.played
                      : !demo                 ? dt
                      : p.paused              ? 0
                                              : dt * p.speed * p.rate;
  p.fx_t += step;
  return step;
}

bool playback_pause_word(DemoPlayback& p, const Timedemo& bench, const std::string& line) {
  if (line.substr(0, line.find(' ')) != "pause" || !bench.active || !bench.paced) return false;
  p.paused = !p.paused;
  return true;
}

void add_playback_commands(ge::console::Console& console, DemoPlayback& p, Timedemo& bench) {
  p.hooks = &console;
  // $cl_demopos: how far the demo playing is, to the tenth ("3:07.4"; "0:00.0" with none).
  console.add_macro(
      "cl_demopos",
      [&bench, &p] { return ge::console::tenths_clock(bench.active ? playback_now(p, bench) : 0); },
      ge::console::MacroKind::plain,
      "How far the recording playing is, to the tenth: 3:07.4 (0:00.0 with none).");
  {
    ge::console::CvarLayer shell(console.cvars(), kLayerShell);
    bind_record_cvars(console, p.record);
    add_packing_cvars(console.cvars());  // demo_qizmo_url
  }
  {
    ge::console::CvarLayer engine(console.cvars(), kLayerEngine);
    ge::replay::add_viewer_overlays(console, p.overlays);             // demo_clock, demo_keys
    ge::replay::add_live_words(console, p.replays.view, p.overlays);  // demo_live, demo_replay...
  }
  add_video_cvars(console, &p.video);  // the engine's demo video (video.cfg)
  {
    ge::console::CvarLayer shooter(console.cvars(), kLayerShooter);
    console.cvars().bind(
        {.name = "demo_video_fov",
         .fallback = "0",
         .help = "How wide a demo's video shows the game, counted as fov is. An upright video is "
                 "narrow, so it gets a wider one of its own.",
         .min = 0,
         .max = kMostVideoFov,
         .values = "0: 90, and 110 in an upright video (the default); 60..140: that many degrees",
         .related = "demo_video_size fov"},
        &p.video_fov);
  }
  bind_xray_cvars(console, p.xray);  // players through walls while watching
  {
    ge::console::CvarLayer classic(console.cvars(), kLayerClassic);
    console.cvars().bind({.name = "demo_startup",
                          .fallback = "",
                          .flags = ge::console::kArchive,
                          .help = "A demo played once when the game starts, when you asked for no "
                                  "map, demo or server.",
                          .kind = ge::console::CvarKind::text,
                          .values = "a demo: its name, as playdemo takes it; empty: none (the "
                                    "default)",
                          .related = "playdemo"},
                         &p.startup);
    console.cvars().bind({.name = "cam_thirdperson",
                          .fallback = "0",
                          .flags = ge::console::kArchive,
                          .help = "Whether the player you watch is seen from behind.",
                          .kind = ge::console::CvarKind::boolean,
                          .values = "0: through his eyes (the default); 1: from behind him",
                          .related = "cam_up cam_lockpos cam_zoomspeed"},
                         &p.third_person);
    console.cvars().bind({.name = "cam_dist",
                          .fallback = "100",
                          .flags = ge::console::kArchive,
                          .help = "How far behind the player you watch the camera sits with "
                                  "cam_thirdperson 1, in units.",
                          .min = 0,
                          .max = 1000,
                          .values = "100: the default; 0..1000: that many units"},
                         &p.behind);
    p.dist_cvar = console.cvars().find("cam_dist");
    console.cvars().bind({.name = "cam_side",
                          .fallback = "0",
                          .flags = ge::console::kArchive,
                          .help = "How far to the side of the player you watch the camera sits "
                                  "with cam_thirdperson 1, in units: to his left, or his right "
                                  "when negative.",
                          .min = -1000,
                          .max = 1000,
                          .values = "0: straight behind (the default); -1000..1000: that many "
                                    "units to his left"},
                         &p.side);
    console.cvars().bind({.name = "cam_up",
                          .fallback = "0",
                          .flags = ge::console::kArchive,
                          .help = "How far above the eye of the player seen from behind the "
                                  "camera sits, in units.",
                          .min = 0,
                          .max = 1000,
                          .values = "0: level with his eye (the default); 0..1000: that many "
                                    "units up, lower where a ceiling is in the way",
                          .related = "cam_thirdperson"},
                         &p.up);
    p.console = &console;
    console.cvars().bind({.name = "demo_info",
                          .fallback = "0",
                          .flags = ge::console::kArchive,
                          .help = "Whether a table of every player shows while you watch a "
                                  "multiview demo.",
                          .kind = ge::console::CvarKind::boolean,
                          .values = "0: hidden (the default); 1: shown"},
                         &p.info);
    console.cvars().bind({.name = "demo_info_setup",
                          .fallback = kMvdInfoSetup,
                          .flags = ge::console::kArchive,
                          .help = "What each row of the players' table says: %n name, %h health, "
                                  "%a armour, %f frags, %l place, %w weapon in hand, %W best "
                                  "weapon, %v rating; a number after % pads, %-12n to the left.",
                          .kind = ge::console::CvarKind::text,
                          .values = "a row's text with its codes"},
                         &p.info_setup);
    console.cvars().bind({.name = "demo_info_header",
                          .fallback = "0",
                          .flags = ge::console::kArchive,
                          .help = "Whether the players' table has a header row.",
                          .kind = ge::console::CvarKind::boolean,
                          .values = "0: none (the default); 1: a header naming each column"},
                         &p.info_header);
    console.cvars().bind({.name = "demo_status",
                          .fallback = "0",
                          .flags = ge::console::kArchive,
                          .help = "Whether the record of the player you watch in a multiview demo "
                                  "shows: what he took, lost and killed with, his lives and quad "
                                  "runs.",
                          .kind = ge::console::CvarKind::boolean,
                          .values = "0: hidden (the default); 1: shown"},
                         &p.status);
    p.cvars = &console.cvars();
    console.cvars().bind({.name = "cam_lockpos",
                          .fallback = "0",
                          .flags = ge::console::kArchive,
                          .help = "Whether the third-person camera stays where it is and turns to "
                                  "follow the player you watch.",
                          .kind = ge::console::CvarKind::boolean,
                          .values = "0: it moves with him (the default); 1: it stays, turned to "
                                    "him",
                          .related = "cam_thirdperson cam_up"},
                         &p.lock_pos);
    console.cvars().bind({.name = "cam_zoomaccel",
                          .fallback = "2000",
                          .flags = ge::console::kArchive,
                          .help = "How fast the third-person camera's zoom gathers speed while "
                                  "forward or back is held, in units a second per second.",
                          .min = 0,
                          .max = 100000,
                          .values = "2000: the default; 0..100000: that many",
                          .related = "cam_zoomspeed cam_thirdperson"},
                         &p.zoom_accel);
    console.cvars().bind({.name = "cam_zoomspeed",
                          .fallback = "300",
                          .flags = ge::console::kArchive,
                          .help = "The third-person camera's fastest zoom, in units a second.",
                          .min = 0,
                          .max = 100000,
                          .values = "300: the default; 0..100000: that many",
                          .related = "cam_zoomaccel cam_thirdperson"},
                         &p.zoom_top);
  }
  ge::console::CvarLayer shooter(console.cvars(), kLayerShooter);
  console.cvars().bind({.name = "demo_wait",
                        .fallback = "0",
                        .flags = ge::console::kArchive,
                        .help = "Whether a demo you watch holds on its last frame when it ends.",
                        .kind = ge::console::CvarKind::boolean,
                        .values = "0: the demo ends (the default); 1: it holds, paused, on its "
                                  "last frame until you seek back or leave",
                        .related = "playdemo"},
                       &p.hold_end);
  console.cvars().bind({.name = "cam_autotrack",
                        .fallback = "0",
                        .flags = ge::console::kArchive,
                        .help = "Whether a multiview demo's view follows the hottest player on its "
                                "own.",
                        .kind = ge::console::CvarKind::boolean,
                        .values = "0: the player you pick (the default); 1: the hottest by armour, "
                                  "weapons, powerups, frags and kill streak",
                        .related = "autotrack cam_hightrack"},
                       &p.autotrack);
  console.cvars().bind({.name = "cam_hightrack",
                        .fallback = "0",
                        .flags = ge::console::kArchive,
                        .help = "Whether the view follows the player with the most frags.",
                        .kind = ge::console::CvarKind::boolean,
                        .values = "0: the player you pick (the default); 1: the top fragger, "
                                  "changing only when someone has more",
                        .related = "cam_autotrack"},
                       &p.hightrack);
  console.add_command("autotrack",
                      "autotrack: Makes a multiview demo's view follow whichever player is "
                      "busiest; typed again, it stops.",
                      [&p, &bench](ge::console::Console& c, const ge::console::Args&) {
                        const bool off = p.autotrack != 0;
                        c.cvars().set("cam_autotrack", off ? "0" : "1", ge::console::Source::code);
                        // Off, the view stays on whoever it is on, a live match's too.
                        if (off) p.track = bench.demo.state.player;
                        c.print(p.autotrack != 0 ? "Autotrack on." : "Autotrack off.");
                      });
  console.set_command_related("autotrack", "cam_autotrack demo_track");
  console.add_command("demo_view",
                      "demo_view <name>: Goes to that player's view when several players' demos of "
                      "one match play as one; alone, it lists the players.",
                      [&p, &bench](ge::console::Console& c, const ge::console::Args& a) {
                        if (a.size() > 1)
                          p.together.player_ask = a[1];
                        else
                          for (const std::string& line : together_lines(p, bench)) c.print(line);
                      });
  console.set_command_related("demo_view", "playdemo demo_track");
  ge::shooter::add_demo_transport(
      console, p,
      {.matches =
           [&bench, &p] {
             if (!p.matches) p.matches = demo_matches(bench.start);
             std::vector<ge::shooter::DemoMatch> out = *p.matches;
             for (ge::shooter::DemoMatch& m : out) m.start_s += playback_shift(p, bench);
             return out;
           },
       .now_s = [&bench, &p] { return playback_now(p, bench); },
       .tracked =
           [&bench, &console, &p](int track) {
             bench.demo.track = track;
             if (p.together.match != nullptr && track >= 0)  // in that player's own demo
               p.together.player_ask = player_name(bench.demo.state.names, track);
             hook_event(console, "f_trackspectate");  // the camera locked on a player
             if (p.autotrack != 0)
               console.cvars().set("cam_autotrack", "0", ge::console::Source::code);
             if (p.hightrack != 0)
               console.cvars().set("cam_hightrack", "0", ge::console::Source::code);
           },
       .highlights = [&p](bool all) { return highlight_lines(p, all); },
       .playing = [&bench] { return bench.active; }});
}

bool playback_begin(DemoPlayback& p, const Timedemo& t, std::string& error) {
  p.paused = false;
  p.seek_ask = -1;
  p.skip_ask = 0;
  p.jump_ask = 0;
  p.pointer = {};
  p.marked_for = -2;
  p.highlights = {};
  p.markers.clear();
  p.end_ask = false;
  p.share_ask = -1;
  p.share_skip_ask = 0;
  p.plan = {};
  p.plan_state = 0;
  p.matches.reset();
  p.match_starts = 0;
  p.watched = nullptr;
  p.keys_state = 0;
  p.keys_read = nullptr;
  replays_reset(p.replays);
  together_reset(p.together);
  p.scans++;
  const bool ok = scan_demo(t.start, p.scan, error);
  if (!ok) p.scan = DemoScan{};
  return ok;
}

// The watched player's record moved on a frame, begun by the game whose recording it is.
void playback_record(DemoPlayback& p, const Demo& d) {
  if (p.watched == nullptr) p.watched = demo_record_for(d);
  if (p.watched != nullptr) p.watched->frame(d);
}

namespace {

// A series' next recording began (demo.hpp's DemoSeries): said, and its highlights found again.
void series_entry_begun(DemoPlayback& p, Timedemo& t, std::vector<std::string>& say) {
  if (!std::exchange(t.entry_begun, false) || t.demo.series == nullptr) return;
  const DemoSeries& s = *t.demo.series;
  say.push_back("playdemo: " + s.names[t.demo.series_at] + " (" +
                std::to_string(t.demo.series_at + 1) + " of " + std::to_string(s.entries.size()) +
                ")");
  p.highlights = {};
  p.markers.clear();
  p.marked_for = -2;
  p.plan = {};
  p.plan_state = 0;
  p.matches.reset();
  p.match_starts = 0;
  p.watched = nullptr;
  p.keys_state = 0;
  p.keys_read = nullptr;
  replays_reset(p.replays);
  std::string error;
  p.scans++;
  if (!scan_demo(t.start, p.scan, error)) p.scan = DemoScan{};
}

}  // namespace

bool playback_bar_shown(const DemoPlayback& p, double now_s) {
  const int bar = bar_mode(p);
  return bar == 2 || (bar == 1 && (now_s <= p.shown_until || p.paused || p.pointer.dragging));
}

bool playback_pointer_shown(const DemoPlayback& p, double now_s) {
  return now_s <= p.shown_until || p.pointer.dragging || (p.paused && bar_mode(p) != 0);
}

bool playback_pointer_seen(DemoPlayback& p, float x, float y, double now_s) {
  if (x != p.pointer_x || y != p.pointer_y) p.shown_until = now_s + kBarShowS;
  p.pointer_x = x;
  p.pointer_y = y;
  return now_s <= p.shown_until;
}

void playback_controls(DemoPlayback& p, const PlaybackInput& in, int w, int h, double length,
                       double now_s, bool live) {
  const float x = in.x, y = in.y;
  playback_pointer_seen(p, x, y, now_s);
  if (playback_bar_shown(p, now_s)) {
    gu::PlayBarLayout l = gu::play_bar_layout(w, h, p.bar_bottom_px);
    if (live) gu::play_bar_add_live(l);
    const gu::PlayBarAct act = gu::play_bar_pointer(p.pointer, l, length, x, y, in.button);
    if (act == gu::PlayBarAct::toggle) p.paused = !p.paused;
    if (act == gu::PlayBarAct::seek) p.seek_ask = p.pointer.at_s;
    if (act == gu::PlayBarAct::live) p.overlays.asks.live = true;
  } else {
    p.pointer.was_down = in.button;
  }
  // The keys.
  bool key = false;
  const auto tap = [&](int k) {
    const bool on = in.tapped(k);
    key = key || on;
    return on;
  };
  const bool next = in.jump && together_on(p.together);  // a joined match's next player
  if (next) p.together.next_ask++;
  const bool space = tap(kKeySpace);
  if ((space && !together_on(p.together)) || tap(kKeyK)) p.paused = !p.paused;
  if (tap(kKeyRight) || tap(kKeyL)) p.skip_ask += p.skip_forward_s;
  if (tap(kKeyLeft) || tap(kKeyJ)) p.skip_ask -= p.skip_back_s;
  if (tap(kKeyUp)) p.speed = step_speed(p.speed, 1);
  if (tap(kKeyDown)) p.speed = step_speed(p.speed, -1);
  if (tap(kKeyPageDown) || tap(kKeyN)) p.jump_ask++;
  if (tap(kKeyPageUp) || tap(kKeyP)) p.jump_ask--;
  if (tap(kKeyV)) p.video_wish = {.of = VideoWish::Of::moment};
  if (tap(kKeyU)) p.video_wish = {.of = VideoWish::Of::moment, .upright = true};
  if (tap(kKeyHome)) p.seek_ask = 0;
  if (tap(kKeyEnd)) p.seek_ask = std::max(0.0, length - 1);
  for (const uint16_t k : {kKeyS, kKeyR, kKeyB})
    if (in.tapped(k) && gr::press_live_key(p.replays.view, p.overlays, live, k, length, now_s))
      key = key || k == kKeyB;
  if (key) p.shown_until = now_s + kBarShowS;
}

TimedemoStep playback_step(DemoPlayback& p, Timedemo& t, const PlaybackInput& in, int w, int h,
                           double wall_dt_s, double now_s, std::vector<std::string>& say,
                           std::string& error) {
  t.smooth = p.lerp != 0;
  t.lerp.curve = p.lerp >= 2;
  t.lerp.even = p.lerp_even;
  t.snap_every_s = p.snap_every_s;
  zoom_third_person(p, in.zoom, wall_dt_s);
  playback_controls(p, in, w, h, playback_length(p, t), now_s, false);
  if (const auto switched = together_step(p, t, say, error)) return *switched;
  const double length = std::max(p.scan.length_s, t.timeline.t);

  playback_follow(p, t, say);
  mark(p, t);
  // The match server's start marker read: the player's f_demomatchstart (a seek back reads the
  // recording again from its start, so only a count that grew runs it).
  if (t.demo.state.match_starts > p.match_starts && p.hooks != nullptr)
    hook_event(*p.hooks, "f_demomatchstart");
  p.match_starts = t.demo.state.match_starts;
  if (const auto replayed = replay_recorded(p, t, wall_dt_s * p.rate, now_s, length, error))
    return *replayed;
  // A skip and a jump become a seek from where the playhead stands.
  const double here = t.timeline.t;
  if ((p.share_ask >= 0 || p.share_skip_ask != 0) && p.scan.length_s <= 0) {
    say.push_back("The demo's length is not known, so it cannot jump by a share of it.");
  } else {
    if (p.share_ask >= 0) p.seek_ask = std::clamp(p.share_ask, 0.0, 1.0) * length;
    if (p.share_skip_ask != 0) p.skip_ask += p.share_skip_ask * length;
  }
  p.share_ask = -1;
  p.share_skip_ask = 0;
  if (std::exchange(p.end_ask, false)) {  // two seconds before the end, rounded up
    const bool in_intermission = t.demo.state.intermission;
    const double to = std::ceil(length) - 2;
    if (to - here < (in_intermission ? 10 : 2)) {
      say.push_back("Too close to the end of the demo.");
    } else {
      p.seek_ask = to;
      t.seek_stops_at_intermission = !in_intermission;
    }
  }
  if (p.skip_ask != 0) {
    p.seek_ask = std::max(0.0, (p.seek_ask >= 0 ? p.seek_ask : here) + p.skip_ask);
    p.skip_ask = 0;
  }
  while (p.jump_ask != 0) {
    const int dir = p.jump_ask > 0 ? 1 : -1;
    const int i = gr::next_highlight(p.highlights.list, p.seek_ask >= 0 ? p.seek_ask : here, dir);
    p.jump_ask -= dir;
    if (i < 0) {
      say.push_back(dir > 0 ? "demo: no highlight after this" : "demo: no highlight before this");
      p.jump_ask = 0;
      break;
    }
    const gr::Highlight& hl = p.highlights.list[static_cast<size_t>(i)];
    p.seek_ask = hl.from_s;
    say.push_back("demo: " + gu::play_clock(hl.at_s) + " " + hl.text);
  }
  if (p.seek_ask >= 0) {
    const double to = std::clamp(p.seek_ask, 0.0, std::max(0.0, length - 0.5));
    p.seek_ask = -1;
    p.shown_until = now_s + kBarShowS;
    p.jumps++;
    t.seek_prints = p.skip_messages == 0;
    const TimedemoStep step = demo_seek(t, to, error);
    series_entry_begun(p, t, say);
    p.watched = nullptr;  // what a seek passed over is not known: gathered again from here
    playback_record(p, t.demo);
    if (t.demo.state.intermission && to > t.timeline.t + 0.5) p.paused = true;  // stopped at one
    return step;
  }
  const TimedemoStep step = playdemo_step(t, wall_dt_s, p.paused ? 0.0 : p.speed * p.rate, error);
  series_entry_begun(p, t, say);
  playback_record(p, t.demo);
  if (step == TimedemoStep::end)
    if (const auto on = together_carry_on(p, t, say, error)) return *on;
  if (step != TimedemoStep::end || p.hold_end == 0) return step;
  if (!p.paused) p.shown_until = now_s + kBarShowS;  // held: the bar shows the way back
  p.paused = true;
  return TimedemoStep::frame;
}

void zoom_third_person(DemoPlayback& p, int dir, double dt_s) {
  if (p.third_person == 0 || dir == 0 || !(dt_s > 0)) {
    if (p.zoom_speed > 0 && p.dist_cvar != nullptr && p.cvars != nullptr)  // the zoom ended
      p.cvars->set(*p.dist_cvar, std::to_string(std::lround(p.behind)), ge::console::Source::code);
    p.zoom_speed = 0;
    return;
  }
  const float dt = static_cast<float>(dt_s);
  p.zoom_speed = std::min(p.zoom_speed + p.zoom_accel * dt, p.zoom_top);
  p.behind = std::max(0.0f, p.behind - static_cast<float>(dir) * p.zoom_speed * dt);
}

float third_person_units(const DemoPlayback& p, bool watching) {
  return p.third_person != 0 && watching ? p.behind : 0;
}

void third_person_eyes(const DemoPlayback& p, bool watching, DemoEyes& e) {
  e.behind = third_person_units(p, watching);
  e.side = p.side;
  e.up = p.up;
  e.lock_pos = p.lock_pos != 0;
}

std::string demo_clock_text(double s) {
  const long long whole = s > 0 ? static_cast<long long>(s) : 0;
  const auto two = [](long long n) {
    return std::string(1, static_cast<char>('0' + n / 10)) + static_cast<char>('0' + n % 10);
  };
  return two(whole / 3600 % 100) + ":" + two(whole / 60 % 60) + ":" + two(whole % 60);
}

void playback_draw(gu::DrawList& overlay, const DemoPlayback& p, const Timedemo& t, int w, int h,
                   double now_s) {
  if (p.overlays.settings.clock != 0) {
    const ge::hud::Style style = hud::hud_style();
    const ge::hud::Frame frame = ge::hud::frame_for(w, h, style);
    const float size = frame.px(style.caption_size);
    const float cell = size * 1.3f;
    const std::string words =
        demo_clock_text(p.overlays.settings.clock == 2 ? t.demo.state.time : playback_now(p, t));
    const float x = frame.safe.x;  // the left edge, two lines above the HUD's top
    const float top = static_cast<float>(h) - p.bar_bottom_px - 2 * cell;
    ge::hud::draw_shadowed(overlay, style.caption_face, size, x, top + size, words, style.ink,
                           style.shadow, frame.px(style.shadow_drop) * 0.5f, gu::Align::left, 1);
  }
  if (p.overlays.settings.keys != 0 && p.keys_read != nullptr) {  // the watched player's keys
    const ge::hud::Style style = hud::hud_style();
    const ge::hud::Frame frame = ge::hud::frame_for(w, h, style);
    const auto player = static_cast<uint32_t>(std::max(0, t.demo.state.player));
    const double at_ms = t.demo.state.time * 1000;
    if (!ge::replay::held_at(*p.keys_read, player, at_ms).empty()) {
      const float size = frame.px(style.caption_size) * 1.6f;
      const float hud_top = static_cast<float>(h) - p.bar_bottom_px;
      ge::hud::draw_keys(overlay, style, {frame.safe.x, hud_top - 5.6f * size}, size,
                         ge::replay::keys_picture(*p.keys_read, player, at_ms));
    }
  }
  if (p.info != 0 && p.console != nullptr) {  // the players' table (demo_info.hpp)
    const ge::hud::Style style = hud::hud_style();
    const ge::hud::Frame frame = ge::hud::frame_for(w, h, style);
    const float size = frame.px(style.caption_size);
    const float cell = size * 1.3f;
    float top = frame.safe.y + cell;  // the top left
    for (const ge::replay::RosterLine& line :
         demo_info_lines(t.demo, p.info_setup, p.info_header != 0, *p.console, p.places)) {
      ge::hud::draw_shadowed(overlay, style.caption_face, size, frame.safe.x, top + size, line.text,
                             line.heading ? style.bad : style.ink, style.shadow,
                             frame.px(style.shadow_drop) * 0.5f, gu::Align::left, 1);
      top += cell;
    }
  }
  if (p.status != 0 && p.console != nullptr) {  // the watched player's record (demo_record.hpp)
    const ge::hud::Style style = hud::hud_style();
    const ge::hud::Frame frame = ge::hud::frame_for(w, h, style);
    const float size = frame.px(style.caption_size) * 0.8f;
    const float cell = size * 1.3f;
    float top = frame.safe.y;  // the top left
    const float x = frame.safe.x;
    for (const DemoStatusLine& line : p.watched != nullptr ? p.watched->lines(t.demo, *p.console)
                                                           : std::vector<DemoStatusLine>{}) {
      ge::hud::draw_shadowed(overlay, style.caption_face, size, x, top + size, line.text,
                             line.title ? style.accent : style.caption, style.shadow,
                             frame.px(style.shadow_drop) * 0.5f, gu::Align::left, 1);
      top += cell;
    }
  }
  {
    const ge::hud::Frame frame = ge::hud::frame_for(w, h, hud::hud_style());
    const float scale = static_cast<float>(h) / 720;
    draw_replay_words(overlay, p.replays, t.demo.state.names, frame.safe.x + 8 * scale,
                      frame.safe.y + 40 * scale, scale);
  }
  if (!playback_bar_shown(p, now_s)) return;
  gu::PlayBarView v;
  if (const int g = game_bar(p); g >= 0) {  // Quake II's: the share played, the clock at 2
    v.percent = true;
    v.clock = g == 2;
  }
  v.length_s = playback_length(p, t);
  v.position_s = playback_now(p, t);
  v.playing = !p.paused;
  v.at_live = p.replays.live && p.replays.view.mode == gr::LiveMode::home;
  v.speed = p.speed;
  std::vector<gu::PlayBarMarker> placed;  // a joined match's, on its clock
  if (const double shift = playback_shift(p, t); shift != 0) {
    placed = p.markers;
    for (gu::PlayBarMarker& m : placed) m.at_s += shift, m.from_s += shift, m.to_s += shift;
  }
  v.markers = placed.empty() ? p.markers : placed;
  v.pointer_x = p.pointer_x;
  v.pointer_y = p.pointer_y;
  v.drag_s = p.pointer.dragging ? p.pointer.at_s : -1;
  const DemoState& s = t.demo.state;
  const size_t n = p.highlights.list.size();
  v.title =
      (s.format == DemoFormat::single ? s.map : player_name(s.names, s.player) + "  ·  " + s.map) +
      "  ·  " + std::to_string(n) + (n == 1 ? " highlight" : " highlights");
  if (p.together.match != nullptr)
    v.title += "  ·  " + std::to_string(p.together.match->views.size()) +
               " players' demos: jump for the next";
  gu::PlayBarLayout l = gu::play_bar_layout(w, h, p.bar_bottom_px);
  if (p.replays.live) gu::play_bar_add_live(l);
  gu::draw_play_bar(overlay, l, v);
}

std::vector<std::string> highlight_lines(const DemoPlayback& p, bool all) {
  std::vector<std::string> out;
  const gr::Highlights everyone = all ? demo_highlights(p.scan, -1) : gr::Highlights{};
  const std::vector<gr::Highlight>& list = all ? everyone.list : p.highlights.list;
  out.reserve(list.size() + 1);
  for (size_t i = 0; i < list.size(); i++) {  // numbered as -demovideo's --highlight=N takes them
    const gr::Highlight& h = list[i];
    out.push_back((all ? std::string() : "#" + std::to_string(i + 1) + "  ") +
                  gu::play_clock(h.at_s) + "  " + player_name(p.scan.names, h.subject) + "  " +
                  h.text);
  }
  if (out.empty()) out.push_back("demo_highlights: none found");
  return out;
}

void add_demo_commands(ge::console::Console& console, std::string& ask, bool& paced,
                       std::vector<std::string>* others) {
  using Con = ge::console::Console;
  // `timedemo 1` times the demos `playdemo` plays after it, until `timedemo 0`; a name times that
  // one.
  auto timed = std::make_shared<bool>(false);
  console.add_command(
      "timedemo",
      "timedemo <demo>: Plays a demo as fast as it can and reports the frame rate. "
      "timedemo 1: every demo played after it is timed, until timedemo 0.",
      [&ask, &paced, timed](Con& c, const ge::console::Args& a) {
        if (a.size() < 2)
          c.print(std::string("timedemo is ") + (*timed ? "1" : "0") +
                  ". Name a demo to time it (timedemo demo1), or 1 to time every demo played.");
        else if (a[1] == "0" || a[1] == "1")
          *timed = a[1] == "1";
        else {
          ask = expand_home(a[1]);
          paced = false;
        }
      });
  console.set_command_related("timedemo", "playdemo");
  console.add_command("playdemo",
                      "playdemo <demo> [demo ...]: Plays a demo at its own pace (timed after "
                      "timedemo 1). With several, all of one match by different players, they play "
                      "as one: jump goes from player to player.",
                      [&ask, &paced, timed, others](Con& c, const ge::console::Args& a) {
                        if (a.size() < 2) {
                          c.print("playdemo: name a demo (playdemo demo1, playdemo match.mvd)");
                        } else {
                          ask = expand_home(a[1]);
                          paced = !*timed;
                          if (others == nullptr) return;
                          others->clear();
                          for (size_t i = 2; i < a.size(); i++)
                            others->push_back(expand_home(a[i]));
                        }
                      });
  console.set_command_related("playdemo", "stopdemo timedemo demos");
}

}  // namespace shooters_edge::client
