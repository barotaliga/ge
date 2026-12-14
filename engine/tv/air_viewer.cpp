// The watcher's end of a TV playlist (air_viewer.hpp): answers taken in, asks, the step, the end.
//
// ge:summary The watcher's end of a TV playlist: answers, asks, the opening, fetches, the end
// ge:keywords tv playlist viewer broadcast live shelf fetch step
// ge:skill replay net
// ge:test tests/tv_air_viewer_test.cpp
#include "tv/air_viewer.hpp"

#include <algorithm>
#include <string_view>
#include <utility>

namespace ge::tv {

namespace {

constexpr double kLiveDriftS = 3;
constexpr double kTrueUpLeast = 0.25, kTrueUpMost = 60;
constexpr int64_t kLastStretchMs = 1500;
constexpr double kSeekWorthS = 0.5;

int64_t ms_of(double s) { return static_cast<int64_t>(s * 1000); }

double secs_of(int64_t ms) { return static_cast<double>(ms) / 1000; }

// Names the entry to show next, where in it, and whether it follows the broadcast's clock.
void want(AirPlay& p, int entry, double from_s, bool live) {
  p.wanted_live = live;
  p.wanted_from_s = from_s;
  p.wanted = entry;
}

bool in_shelf(const AirViewer& v, int i) {
  return i >= 0 && i < static_cast<int>(v.node.shelf.size());
}

void reorder(AirViewer& v, int pinned) {
  v.play.order = playlist_order(air_count(v), v.play.shuffled, v.play.seed, pinned);
}

const std::string& list_id(const AirViewer& v, int i) {
  static const std::string kNone;
  return in_shelf(v, i) ? v.node.shelf[static_cast<size_t>(i)].id : kNone;
}

int found_again(const AirViewer& v, const std::string& id) {
  return id.empty() ? -1 : shelf_find(v.node.shelf, id);
}

// The broadcast's epoch placed off the node's report: its offset plus every earlier entry's length.
int64_t placed_epoch(const Watch& w, int64_t now_ms) {
  int64_t into = 0;
  if (w.on_air.entry >= 0) {
    into = w.on_air.offset_ms;
    const auto upto = std::min(static_cast<size_t>(w.on_air.entry), w.playlist.entries.size());
    for (size_t i = 0; i < upto; ++i) into += std::max<int64_t>(0, w.playlist.entries[i].length_ms);
  }
  return now_ms - into;
}

void take_air(AirViewer& v, const Watch& w, int64_t now_ms) {
  if (w.playlists == v.node.air_taken) return;
  v.node.air_taken = w.playlists;
  v.node.air_came = true;
  v.node.air = w.playlist;
  v.node.air.epoch_ms = placed_epoch(w, now_ms);
  if (v.play.list >= 0) return;
  if (v.play.playing >= air_count(v)) v.play.playing = -1;
  reorder(v, v.play.playing);
}

// Whether share text asks for the page of lists by name, with or without its leading mark.
bool names_page(std::string_view text) {
  if (text.starts_with('#')) text.remove_prefix(1);
  return text == "playlists";
}

// A long playlist's fetched entries survive a new shelf that still names it by the same key.
void keep_fetched(std::vector<NamedPlaylist>& fresh, const std::vector<NamedPlaylist>& old) {
  for (NamedPlaylist& p : fresh) {
    if (!p.list.entries.empty() || p.entries_key.empty()) continue;
    const int was = shelf_find(old, p.id);
    if (was < 0) continue;
    const NamedPlaylist& before = old[static_cast<size_t>(was)];
    if (before.entries_key == p.entries_key) p.list.entries = before.list.entries;
  }
}

void take_shelf(AirViewer& v, const Watch& w) {
  if (w.shelves == v.node.shelf_taken) return;
  v.node.shelf_taken = w.shelves;
  v.node.shelf_came = true;
  const std::string current = list_id(v, v.play.list);
  const std::string listed = list_id(v, v.listing.list);
  const std::string fetched = v.play.fetching_entries ? list_id(v, *v.play.fetching_entries) : "";
  std::vector<NamedPlaylist> fresh = w.shelf;
  keep_fetched(fresh, v.node.shelf);
  v.node.shelf = std::move(fresh);
  v.listing.list = found_again(v, listed);
  if (v.play.fetching_entries) v.play.fetching_entries = found_again(v, fetched);
  if (v.play.list < 0 || list_id(v, v.play.list) == current) return;
  v.play.list = found_again(v, current);
  if (v.play.list < 0) v.play.playing = v.play.wanted = -1;
  reorder(v, v.play.playing);
}

// What a shared moment, or its absence, opens first.
enum class FirstShow : uint8_t { named_list, shared_recording, broadcast, shelf_page, nothing };

FirstShow first_show(const AirViewer& v, int list, int hashed) {
  if (list >= 0) return FirstShow::named_list;
  if (hashed >= 0 && !v.opening.page_asked) return FirstShow::shared_recording;
  if (air_on(v)) return FirstShow::broadcast;
  return v.node.shelf.empty() ? FirstShow::nothing : FirstShow::shelf_page;
}

void decide_opening(AirViewer& v) {
  const bool both = v.node.air_came && v.node.shelf_came;
  if (!both || std::exchange(v.opening.decided, true)) return;
  const AirOpening& o = v.opening;
  const int list = found_again(v, o.list_id);
  const int hashed = o.hash.empty() ? -1 : playlist_find(v.node.air, o.hash);
  switch (first_show(v, list, hashed)) {
    case FirstShow::named_list:
      air_open_list(v, list, 0, o.t_s, o.hash);
      break;
    case FirstShow::shared_recording:
      air_play(v, hashed, o.t_s);
      break;
    case FirstShow::broadcast:
      air_live_again(v);
      break;
    case FirstShow::shelf_page:
      air_open_list(v, 0, 0, 0);
      v.overlay.page = true;
      break;
    case FirstShow::nothing:
      break;
  }
  v.overlay.page = v.overlay.page || (o.page_asked && !v.node.shelf.empty());
}

struct Taken {
  std::vector<uint8_t> bytes;
  bool missing{false};
};

Taken take_fetch(Watch& w) {
  Taken t{std::move(w.fetched), w.fetch_missing};
  w.fetched.clear();
  w.fetch_missing = false;
  w.fetch_done = false;
  return t;
}

// A long playlist's entries as they came back: which list, and whether they could be read.
struct EntriesBack {
  int list{-1};
  bool missing{false};
  bool read{false};
  Playlist got;
};

std::optional<EntriesBack> entries_back(AirViewer& v, Watch& w) {
  if (!w.fetch_done || !v.play.fetching_entries) return std::nullopt;
  EntriesBack back;
  back.list = *v.play.fetching_entries;
  v.play.fetching_entries.reset();
  const Taken t = take_fetch(w);
  back.missing = t.missing;
  back.read = !t.missing && playlist_entries_read(t.bytes, back.got);
  return back;
}

// Stores what came back; when the listing waited on it, opens the list or says why not.
std::optional<AirResult> apply_entries(AirViewer& v, EntriesBack& back, const AirWords& words) {
  if (!in_shelf(v, back.list)) return std::nullopt;
  NamedPlaylist& named = v.node.shelf[static_cast<size_t>(back.list)];
  if (back.read) named.list.entries = std::move(back.got.entries);
  if (back.list != v.listing.list) return std::nullopt;
  const AirListing waited = std::exchange(v.listing, AirListing{});
  if (back.read && !named.list.entries.empty()) {
    air_open_list(v, back.list, waited.entry, waited.t_s, waited.hash);
    return std::nullopt;
  }
  const std::string said = back.missing ? words.gone(named.title) : words.unreadable(named.title);
  return AirResult{AirOutcome::failed, said, "playlist " + named.id + " key " + named.entries_key};
}

// Sends one request for the listing's entries, unless a download is already under way.
std::optional<AirResult> ask_entries(AirViewer& v, const AirWords& words,
                                     const std::function<void(std::vector<uint8_t>)>& send) {
  const bool busy = v.play.fetching >= 0 || v.play.fetching_entries.has_value();
  if (busy || v.listing.asked || v.listing.list < 0) return std::nullopt;
  const int list = v.listing.list;
  v.listing.asked = true;
  v.play.fetching_entries = list;
  const NamedPlaylist& named = v.node.shelf[static_cast<size_t>(list)];
  send(tv_get(named.entries_key));
  return AirResult{AirOutcome::loading, words.loading(named.title), {}};
}

std::optional<AirResult> step_entries(AirViewer& v, Watch& w, const AirWords& words,
                                      const std::function<void(std::vector<uint8_t>)>& send) {
  std::optional<EntriesBack> back = entries_back(v, w);
  std::optional<AirResult> said = back ? apply_entries(v, *back, words) : std::nullopt;
  return said ? said : ask_entries(v, words, send);
}

// Whether a live join is still owed its one correction, and the player can take it now.
bool true_up_due(const AirViewer& v, const AirPlayer& player) {
  const bool owed = v.overlay.true_up && v.play.wanted < 0;
  return owed && !player.seek_pending() && player.timeline_s() > 0;
}

// Once after a live join: catches the picture up with the broadcast when it fell a little behind.
void true_up(AirViewer& v, const AirPlayer& player, double now_s) {
  if (!true_up_due(v, player)) return;
  v.overlay.true_up = false;
  const PlaylistAt at = air_broadcast(v, now_s);
  if (at.entry != v.play.playing) return;
  const double behind = secs_of(at.offset_ms) - player.timeline_s();
  const bool worth = behind > kTrueUpLeast && behind < kTrueUpMost;
  if (worth) player.seek(secs_of(at.offset_ms));
}

AirResult open_fetched(AirViewer& v, Watch& w, const AirPlayer& player, const AirWords& words,
                       double now_s) {
  const int entry = std::exchange(v.play.fetching, -1);
  const bool stale = v.play.fetching_list != v.play.list;
  Taken got = take_fetch(w);
  if (stale || entry != v.play.wanted) return {};
  const bool live = v.play.wanted_live;
  const double from = v.play.wanted_from_s;
  v.play.wanted = -1;
  v.play.wanted_live = false;
  const std::string& title = playlist_title(air_entries(v)[static_cast<size_t>(entry)]);
  if (got.missing) return {AirOutcome::failed, words.gone(title), {}};
  std::string why;
  if (!player.open(std::move(got.bytes), title, why)) {
    return {AirOutcome::failed, words.unplayable(title), why};
  }
  double start = from;
  if (live) {
    start = static_cast<double>(air_broadcast(v, now_s).offset_ms) / 1000;
    player.speed(1);
    v.overlay.true_up = true;
  }
  if (start > kSeekWorthS) player.seek(start);
  v.play.playing = entry;
  v.overlay.panel_row = entry;
  return {AirOutcome::opened, {}, {}};
}

// The wanted entry is already the one playing: only its place changes.
AirResult move_within(AirViewer& v, const AirPlayer& player, double now_s) {
  v.play.wanted = -1;
  if (!std::exchange(v.play.wanted_live, false)) {
    player.seek(v.play.wanted_from_s);
    return {};
  }
  const int64_t into_ms = air_broadcast(v, now_s).offset_ms;
  player.seek(static_cast<double>(into_ms) / 1000);
  player.pause(false);
  player.speed(1);
  return {};
}

AirResult ask_for(AirViewer& v, const AirWords& words,
                  const std::function<void(std::vector<uint8_t>)>& send) {
  const int e = v.play.wanted;
  const PlaylistEntry& chosen = air_entries(v)[static_cast<size_t>(e)];
  v.play.fetching = e;
  v.play.fetching_list = v.play.list;
  send(tv_get(chosen.sha256));
  return {AirOutcome::loading, words.loading(playlist_title(chosen)), {}};
}

AirResult step_play(AirViewer& v, Watch& w, const AirPlayer& player, const AirWords& words,
                    double now_s, const std::function<void(std::vector<uint8_t>)>& send) {
  const AirPlay& p = v.play;
  const bool same = p.wanted >= 0 && p.wanted == p.playing;
  if (same && player.active()) return move_within(v, player, now_s);
  if (p.fetching >= 0) return w.fetch_done ? open_fetched(v, w, player, words, now_s) : AirResult{};
  const bool askable = p.wanted >= 0 && p.wanted < air_count(v);
  return askable ? ask_for(v, words, send) : AirResult{};
}

}  // namespace

const std::vector<PlaylistEntry>& air_entries(const AirViewer& v) {
  return in_shelf(v, v.play.list) ? v.node.shelf[static_cast<size_t>(v.play.list)].list.entries
                                  : v.node.air.entries;
}

int air_count(const AirViewer& v) { return static_cast<int>(air_entries(v).size()); }

bool air_on(const AirViewer& v) { return !v.node.air.entries.empty(); }

bool air_showing(const AirViewer& v) { return air_on(v) || !v.node.shelf.empty(); }

int air_page_rows(const AirViewer& v) {
  return static_cast<int>(v.node.shelf.size()) + (air_on(v) ? 1 : 0);
}

bool air_read_moment(AirViewer& v, std::string_view text) {
  AirOpening read;
  read.list_id = share_list(text);
  read.page_asked = names_page(text);
  const bool hashed = share_parse(text, read.hash, read.t_s);
  read.decided = v.opening.decided;
  v.opening = std::move(read);
  return hashed || v.opening.page_asked || !v.opening.list_id.empty();
}

std::vector<std::vector<uint8_t>> air_first_asks() { return {tv_playlist_ask(), tv_shelf_ask()}; }

PlaylistAt air_broadcast(const AirViewer& v, double now_s) {
  return playlist_at(v.node.air, ms_of(now_s));
}

bool air_live(const AirViewer& v, double now_s, double timeline_s) {
  const bool settled = v.play.wanted < 0 && v.play.list < 0 && v.play.playing >= 0;
  if (!settled) return false;
  const PlaylistAt at = air_broadcast(v, now_s);
  const double drift = timeline_s - static_cast<double>(at.offset_ms) / 1000;
  return at.entry == v.play.playing && drift * drift <= kLiveDriftS * kLiveDriftS;
}

void air_play(AirViewer& v, int entry, double at_s) {
  const bool fits = entry >= 0 && entry < air_count(v);
  if (!fits) return;
  v.play.reached_end = false;
  want(v.play, entry, std::max(at_s, 0.0), false);
}

void air_live_again(AirViewer& v) {
  if (v.node.air.entries.empty()) return;
  v.listing.list = -1;
  const bool from_list = v.play.list >= 0;
  if (from_list) {
    // Back from a picked playlist: the broadcast's own order again, nothing playing.
    v.play.reached_end = false;
    v.play.playing = v.play.list = -1;
    reorder(v, -1);
  }
  want(v.play, v.play.playing < 0 ? 0 : v.play.playing, 0, true);
}

void air_skip(AirViewer& v, int by) {
  const bool chosen = v.play.wanted >= 0 && !v.play.wanted_live;
  const int target = playlist_step(v.play.order, chosen ? v.play.wanted : v.play.playing, by);
  air_play(v, target, 0);
}

void air_shuffle(AirViewer& v, bool on) {
  v.play.shuffled = on;
  if (on) v.play.seed = v.play.seed * 1664525u + 1013904223u;
  reorder(v, v.play.playing);
}

namespace {

// A long playlist whose entries are not here yet: the opening waits in the listing until they are.
void wait_for_entries(AirViewer& v, int list, int entry, double at_s, std::string_view hash) {
  v.play.order.clear();
  v.listing = AirListing{.list = list,
                         .entry = std::max(0, entry),
                         .t_s = at_s,
                         .hash = std::string(hash),
                         .asked = false};
}

// Where an opened list starts: the shared recording when it names one, else the entry asked for.
std::pair<int, double> list_start(const Playlist& list, int entry, double at_s,
                                  std::string_view hash) {
  if (hash.empty()) return {std::max(0, entry), at_s};
  const int found = playlist_find(list, hash);
  return found < 0 ? std::pair<int, double>{0, 0} : std::pair<int, double>{found, at_s};
}

}  // namespace

void air_open_list(AirViewer& v, int list, int entry, double at_s, std::string_view hash) {
  if (!in_shelf(v, list)) return;
  v.play.playing = v.play.wanted = -1;
  v.play.list = list;
  const NamedPlaylist& named = v.node.shelf[static_cast<size_t>(list)];
  if (named.list.entries.empty() && !named.entries_key.empty()) {
    return wait_for_entries(v, list, entry, at_s, hash);
  }
  v.listing.list = -1;
  reorder(v, -1);
  const auto [first, from] = list_start(named.list, entry, at_s, hash);
  air_play(v, first, from);
}

AirResult air_step(AirViewer& v, Watch& w, const AirPlayer& player, const AirWords& words,
                   double now_s, const std::function<void(std::vector<uint8_t>)>& send) {
  take_air(v, w, ms_of(now_s));
  take_shelf(v, w);
  decide_opening(v);
  if (!air_showing(v) || !v.opening.decided) return {};
  if (std::optional<AirResult> listed = step_entries(v, w, words, send)) return *listed;
  true_up(v, player, now_s);
  if (v.play.wanted_live) {
    const PlaylistAt at = air_broadcast(v, now_s);
    if (at.entry >= 0) v.play.wanted = at.entry;
  }
  return step_play(v, w, player, words, now_s, send);
}

namespace {

void ended_in_list(AirViewer& v) {
  if (v.play.reached_end) return;
  const bool last = !v.play.order.empty() && v.play.order.back() == v.play.playing;
  if (!last) return air_skip(v, 1);
  v.play.reached_end = true;
  v.overlay.page_row = v.play.list + (air_on(v) ? 1 : 0);
  v.overlay.page = true;
}

void ended_while_airing(AirViewer& v, double now_s) {
  const std::vector<PlaylistEntry>& list = v.node.air.entries;
  const int here = v.play.playing;
  if (here >= static_cast<int>(list.size())) return;
  const int after = here + 1 < static_cast<int>(list.size()) ? here + 1 : 0;
  const PlaylistAt now = air_broadcast(v, now_s);
  const int64_t left = list[static_cast<size_t>(here)].length_ms - now.offset_ms;
  const bool still_here = now.entry == here && left < kLastStretchMs;
  const bool just_past = now.entry == after && now.offset_ms < kLastStretchMs;
  if (!still_here && !just_past) return air_skip(v, 1);
  want(v.play, after, 0, just_past);
}

}  // namespace

void air_ended(AirViewer& v, double now_s) {
  if (v.play.wanted >= 0 || v.play.playing < 0) return;
  if (v.play.list >= 0) {
    ended_in_list(v);
  } else {
    ended_while_airing(v, now_s);
  }
}

std::string air_moment(const AirViewer& v, const AirPlayer& player) {
  const int at = v.play.playing;
  if (at < 0 || at >= air_count(v) || !player.active()) return {};
  std::string text = share_text(air_entries(v)[static_cast<size_t>(at)], player.timeline_s());
  if (v.play.list >= 0) text = "list=" + list_id(v, v.play.list) + "&" + text;
  return text;
}

}  // namespace ge::tv
