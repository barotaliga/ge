// A viewer's end of a playlist on the air (tv_program.hpp).
//
// ge:summary The TV playlist's viewer: the entry on the air fetched and opened at its moment, the
// ge:summary asks, the strip and the playlist drawn
// ge:keywords tv playlist program viewer live next previous shuffle strip panel share
// ge:skill net replay ui
// ge:test tests/shooters_edge_tv_program_test.cpp
#include "shooters_edge/client/tv/tv_program.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include "shooters_edge/client/demos/demo.hpp"
#include "ui/font.hpp"

namespace shooters_edge::client {

namespace {

namespace gu = ge::ui;

// The keys by their USB HID scancode (the platform's key numbers).
constexpr int kKeyA = 4, kKeyB = 5, kKeyS = 22, kKeyEnter = 40, kKeyEscape = 41, kKeyTab = 43;
constexpr int kKeyComma = 54, kKeyPeriod = 55, kKeyDown = 81, kKeyUp = 82;

constexpr int kFetchingList = -3;  // `fetching` while a long playlist's entries come

constexpr gu::Color kInk = gu::hex(0xffffff);
constexpr gu::Color kDim = gu::hex(0xffffff, 0.7f);
constexpr gu::Color kLive = gu::hex(0xe5322d);
constexpr gu::Color kPlate = gu::hex(0x0c1014, 0.78f);
constexpr gu::Color kButton = gu::hex(0xffffff, 0.16f);
constexpr gu::Color kOn = gu::hex(0x2f8fdd, 0.85f);

// The list next and previous walk: the picked playlist's, else the broadcast's.
const ge::tv::Playlist& walked(const TvProgram& p) {
  return p.in >= 0 && p.in < static_cast<int>(p.shelf.size())
             ? p.shelf[static_cast<size_t>(p.in)].list
             : p.list;
}

int count_of(const TvProgram& p) { return static_cast<int>(walked(p).entries.size()); }

const ge::tv::PlaylistEntry* entry_of(const TvProgram& p, int i) {
  return i >= 0 && i < count_of(p) ? &walked(p).entries[static_cast<size_t>(i)] : nullptr;
}

bool on_air(const TvProgram& p) { return !p.list.entries.empty(); }
bool nothing(const TvProgram& p) { return !on_air(p) && p.shelf.empty(); }
// The Playlists page's rows: the broadcast first when there is one, then the shelf.
int browse_rows(const TvProgram& p) {
  return static_cast<int>(p.shelf.size()) + (on_air(p) ? 1 : 0);
}

std::string clock_of(double s) {
  const int64_t whole = static_cast<int64_t>(std::max(s, 0.0));
  const std::string sec = std::to_string(whole % 60);
  return std::to_string(whole / 60) + ":" + (sec.size() < 2 ? "0" + sec : sec);
}

// Where everything sits on a `w` x `h` target.
struct Layout {
  float s = 1;                                      // the scale: 1 at 720 px high
  gu::Rect strip, live, prev, next, shuffle, list;  // the strip and its buttons
  gu::Rect lists;                                   // the Playlists button (no width: none)
  gu::Rect page;                                    // the Playlists page
  int page_first = 0, page_rows = 0;
  float page_row_h = 0, page_rows_y = 0;
  gu::Rect page_row(int i) const {
    return {page.x, page_rows_y + static_cast<float>(i - page_first) * page_row_h, page.w,
            page_row_h};
  }
  float title_x = 0, title_right = 0, baseline = 0;  // the strip's words
  gu::Rect panel;                                    // the playlist
  int first = 0, rows = 0;                           // the rows shown: `first` on
  float row_h = 0, rows_y = 0;
  gu::Rect row(int i) const {
    return {panel.x, rows_y + static_cast<float>(i - first) * row_h, panel.w, row_h};
  }
};

Layout layout_of(const TvProgram& p, int w, int h) {
  Layout l;
  const float fw = static_cast<float>(w), fh = static_cast<float>(h);
  l.s = std::clamp(fh / 720.0f, 0.6f, 2.5f);
  const float s = l.s, pad = 10 * s, bh = 30 * s;
  const gu::Font& font = gu::ui_font();
  const auto width = [&](std::string_view t) { return font.advance(t, 17 * s) + 20 * s; };
  l.strip = {pad, pad, fw - 2 * pad, bh + 2 * 6 * s};
  const float y = l.strip.y + 6 * s;
  l.baseline = y + 21 * s;
  l.live = {l.strip.x + 6 * s, y, on_air(p) ? width("BACK TO LIVE") : 0.0f, bh};
  float x = l.strip.right() - 6 * s;
  const auto from_right = [&](std::string_view t) {
    const float bw = width(t);
    x -= bw;
    const gu::Rect r{x, y, bw, bh};
    x -= 6 * s;
    return r;
  };
  if (!p.shelf.empty()) l.lists = from_right("PLAYLISTS");
  l.list = from_right("PLAYLIST");
  l.shuffle = from_right("SHUFFLE");
  l.next = from_right("NEXT >");
  l.prev = from_right("< PREV");
  l.title_x = l.live.right() + 12 * s;
  l.title_right = x - 6 * s;
  l.row_h = 34 * s;
  l.rows = std::min(count_of(p), kProgramRows);
  l.first = std::clamp(p.cursor - l.rows / 2, 0, std::max(0, count_of(p) - l.rows));
  const float pw = std::min(fw - 2 * pad, 820 * s);
  const float ph = 48 * s + static_cast<float>(l.rows) * l.row_h + 10 * s;
  l.panel = {(fw - pw) / 2, std::max(l.strip.bottom() + pad, (fh - ph) / 2), pw, ph};
  l.rows_y = l.panel.y + 48 * s;
  l.page_row_h = 58 * s;
  const int most =
      std::max(1, static_cast<int>((fh - l.strip.bottom() - 3 * pad - 48 * s) / l.page_row_h));
  l.page_rows = std::min({browse_rows(p), 8, most});
  l.page_first =
      std::clamp(p.browse_cursor - l.page_rows / 2, 0, std::max(0, browse_rows(p) - l.page_rows));
  const float qh = 48 * s + static_cast<float>(l.page_rows) * l.page_row_h + 10 * s;
  l.page = {(fw - pw) / 2, std::max(l.strip.bottom() + pad, (fh - qh) / 2), pw, qh};
  l.page_rows_y = l.page.y + 48 * s;
  return l;
}

// `text` cut to fit `room` px at `size`, ended by two dots when cut.
std::string fitted(const gu::Font& font, float size, std::string text, float room) {
  if (font.advance(text, size) <= room) return text;
  while (!text.empty() && font.advance(text + "..", size) > room) text.pop_back();
  return text + "..";
}

}  // namespace

bool program_listed(const TvProgram& p) { return !nothing(p); }

int program_count(const TvProgram& p) { return count_of(p); }

void program_ask(const ProgramSend& send) {
  send(ge::tv::tv_playlist_ask());
  send(ge::tv::tv_shelf_ask());
}

bool program_open_share(TvProgram& p, std::string_view text) {
  p.share_list = ge::tv::share_list(text);
  p.share_browse = text == "playlists" || text == "#playlists";
  const bool moment = ge::tv::share_parse(text, p.share_hash, p.share_at_s);
  return moment || !p.share_list.empty() || p.share_browse;
}

ge::tv::PlaylistAt program_on_air(const TvProgram& p, double now_s) {
  return ge::tv::playlist_at(p.list, static_cast<int64_t>(now_s * 1000));
}

bool program_live(const TvProgram& p, const Timedemo& t, double now_s) {
  if (p.entry < 0 || p.want >= 0 || p.in >= 0) return false;
  const ge::tv::PlaylistAt on = program_on_air(p, now_s);
  return on.entry == p.entry &&
         std::fabs(t.timeline.t - static_cast<double>(on.offset_ms) / 1000.0) <= kLiveSlackS;
}

void program_play(TvProgram& p, int entry, double at_s) {
  if (entry_of(p, entry) == nullptr) return;
  p.want = entry;
  p.want_at_s = std::max(at_s, 0.0);
  p.want_live = false;
  p.at_end = false;
}

void program_go_live(TvProgram& p) {
  if (!on_air(p)) return;
  p.listing = -1;
  if (p.in >= 0) {  // out of a picked playlist: the broadcast's list is walked again
    p.in = -1;
    p.entry = -1;
    p.at_end = false;
    p.order = ge::tv::playlist_order(count_of(p), p.shuffle, p.seed, -1);
  }
  p.want = std::max(p.entry, 0);  // named anew from the broadcast when it is carried out
  p.want_at_s = 0;
  p.want_live = true;
}

void program_skip(TvProgram& p, int step) {
  const int from = p.want >= 0 && !p.want_live ? p.want : p.entry;
  program_play(p, ge::tv::playlist_step(p.order, from, step), 0);
}

void program_shuffle(TvProgram& p, bool on) {
  p.shuffle = on;
  if (on) p.seed = p.seed * 1664525u + 1013904223u;  // another order each time it is turned on
  p.order = ge::tv::playlist_order(count_of(p), on, p.seed, p.entry);
}

void program_open_list(TvProgram& p, int shelf_index, int entry, double at_s,
                       std::string_view hash) {
  if (shelf_index < 0 || shelf_index >= static_cast<int>(p.shelf.size())) return;
  p.in = shelf_index;
  p.entry = -1;
  p.want = -1;
  const ge::tv::NamedPlaylist& n = p.shelf[static_cast<size_t>(shelf_index)];
  if (n.list.entries.empty() && !n.entries_key.empty()) {  // its entries are fetched first
    p.listing = shelf_index;
    p.listing_entry = std::max(entry, 0);
    p.listing_at_s = at_s;
    p.listing_hash = hash;
    p.listing_asked = false;
    p.order.clear();
    return;
  }
  p.listing = -1;
  p.order = ge::tv::playlist_order(count_of(p), p.shuffle, p.seed, -1);
  if (!hash.empty()) {  // a link's recording, else the playlist's start
    const int found = ge::tv::playlist_find(n.list, hash);
    entry = std::max(found, 0);
    at_s = found >= 0 ? at_s : 0;
  }
  program_play(p, std::max(entry, 0), at_s);
}

ProgramNews program_step(TvProgram& p, ge::tv::Watch& watch, Timedemo& t, DemoPlayback& playback,
                         double now_s, const ProgramSend& send, std::string& line,
                         std::string& error) {
  const int64_t now_ms = static_cast<int64_t>(now_s * 1000);
  if (watch.playlists != p.answers) {  // the node's playlist, and where it stood as it answered
    p.answers = watch.playlists;
    p.have = true;
    p.list = watch.playlist;
    int64_t before = watch.on_air.offset_ms;
    for (int i = 0; i < watch.on_air.entry && i < count_of(p); i++)
      before += std::max<int64_t>(p.list.entries[static_cast<size_t>(i)].length_ms, 0);
    p.list.epoch_ms = now_ms - (watch.on_air.entry < 0 ? 0 : before);
    if (p.in < 0) {
      if (p.entry >= count_of(p)) p.entry = -1;
      p.order = ge::tv::playlist_order(count_of(p), p.shuffle, p.seed, p.entry);
    }
  }
  if (watch.shelves != p.shelf_answers) {  // the node's playlists to browse
    p.shelf_answers = watch.shelves;
    p.have_shelf = true;
    const std::string was = p.in >= 0 ? p.shelf[static_cast<size_t>(p.in)].id : std::string();
    const std::string was_listing =
        p.listing >= 0 ? p.shelf[static_cast<size_t>(p.listing)].id : std::string();
    std::vector<ge::tv::NamedPlaylist> kept = std::move(p.shelf);
    p.shelf = watch.shelf;
    for (ge::tv::NamedPlaylist& n : p.shelf) {  // a long playlist's entries fetched stay
      const int old = ge::tv::shelf_find(kept, n.id);
      if (old >= 0 && n.list.entries.empty() && !n.entries_key.empty() &&
          kept[static_cast<size_t>(old)].entries_key == n.entries_key)
        n.list = std::move(kept[static_cast<size_t>(old)].list);
    }
    if (p.listing >= 0) p.listing = ge::tv::shelf_find(p.shelf, was_listing);
    if (p.fetching == kFetchingList) p.fetching_in = ge::tv::shelf_find(p.shelf, was_listing);
    if (!was.empty() && (p.in >= static_cast<int>(p.shelf.size()) ||
                         p.shelf[static_cast<size_t>(p.in)].id != was)) {
      p.in = ge::tv::shelf_find(p.shelf, was);  // it moved or left: followed, or dropped
      if (p.in < 0) p.entry = p.want = -1;
      p.order = ge::tv::playlist_order(count_of(p), p.shuffle, p.seed, p.entry);
    }
  }
  if (!p.started && p.have && p.have_shelf) {  // what opens first: a link's, else the broadcast
    p.started = true;
    const int named = ge::tv::shelf_find(p.shelf, p.share_list);
    if (named >= 0) {
      program_open_list(p, named, 0, p.share_at_s, p.share_hash);
    } else if (const int shared = ge::tv::playlist_find(p.list, p.share_hash);
               shared >= 0 && !p.share_browse) {
      program_play(p, shared, p.share_at_s);
    } else if (on_air(p)) {
      program_go_live(p);
    } else if (!p.shelf.empty()) {  // nothing on the air: the first playlist, under the page
      program_open_list(p, 0, 0, 0);
      p.browse = true;
    }
    p.browse = p.browse || (p.share_browse && !p.shelf.empty());
  }
  if (nothing(p) || !p.started) return ProgramNews::none;

  // A long playlist's entries: asked for once nothing else comes, then it plays.
  if (p.fetching == kFetchingList && watch.fetch_done) {
    p.fetching = -1;
    const std::vector<uint8_t> bytes = std::move(watch.fetched);
    const bool missing = std::exchange(watch.fetch_missing, false);
    watch.fetched.clear();
    watch.fetch_done = false;
    const int into = p.fetching_in;
    if (into >= 0 && into < static_cast<int>(p.shelf.size())) {
      ge::tv::NamedPlaylist& n = p.shelf[static_cast<size_t>(into)];
      ge::tv::Playlist read;
      const bool good = !missing && ge::tv::playlist_entries_read(bytes, read);
      if (good) n.list = std::move(read);
      if (p.listing == into) {
        p.listing = -1;
        if (!good || n.list.entries.empty()) {
          line =
              missing ? "The TV no longer has " + n.title + "." : n.title + " cannot be read here.";
          error = "the entries of playlist " + n.id + " (" + n.entries_key + ")" +
                  (missing ? " are not on the node" : " did not read");
          return ProgramNews::failed;
        }
        program_open_list(p, into, p.listing_entry, p.listing_at_s, p.listing_hash);
      }
    }
  }
  if (p.listing >= 0 && !p.listing_asked && p.fetching < 0) {
    const ge::tv::NamedPlaylist& n = p.shelf[static_cast<size_t>(p.listing)];
    send(ge::tv::tv_get(n.entries_key));
    p.fetching = kFetchingList;
    p.fetching_in = p.listing;
    p.listing_asked = true;
    line = "Loading " + n.title + "...";
    return ProgramNews::loading;
  }

  // A live start's seek read a while; once it is done, the moment is trued up, once.
  if (p.settle && p.want < 0 && playback.seek_ask < 0 && t.timeline.t > 0) {
    p.settle = false;
    const ge::tv::PlaylistAt on = program_on_air(p, now_s);
    const double to = static_cast<double>(on.offset_ms) / 1000.0;
    if (on.entry == p.entry && to - t.timeline.t > 0.25 && to - t.timeline.t < 60)
      playback.seek_ask = to;
  }

  if (p.want >= 0 && p.want_live) {
    const ge::tv::PlaylistAt on = program_on_air(p, now_s);
    if (on.entry >= 0) p.want = on.entry;
  }
  // The recording asked for is the one playing: a seek, nothing fetched.
  if (p.want >= 0 && p.want == p.entry && t.active) {
    const ge::tv::PlaylistAt on = program_on_air(p, now_s);
    playback.seek_ask = p.want_live ? static_cast<double>(on.offset_ms) / 1000.0 : p.want_at_s;
    if (p.want_live) {
      playback.paused = false;
      playback.speed = 1;
    }
    p.want = -1;
    return ProgramNews::none;
  }

  if (p.fetching >= 0 && watch.fetch_done) {  // the node sent the whole recording
    const int got = p.fetching_in == p.in ? std::exchange(p.fetching, -1) : -2;
    p.fetching = -1;
    std::vector<uint8_t> bytes = std::move(watch.fetched);
    const bool missing = std::exchange(watch.fetch_missing, false);
    watch.fetched.clear();
    watch.fetch_done = false;
    const ge::tv::PlaylistEntry* e = entry_of(p, got);
    if (got == p.want && e != nullptr) {  // else an older ask's: dropped
      p.want = -1;
      const std::string title = ge::tv::playlist_title(*e);
      if (missing) {
        line = "The TV no longer has " + title + ".";
        return ProgramNews::failed;
      }
      Timedemo next;
      next.name = next.found = title;
      if (!open_demo(std::move(bytes), next.demo, error)) {
        line = title + " cannot be played here.";
        return ProgramNews::failed;
      }
      next.start = next.demo;
      next.active = next.paced = next.smooth = true;
      next.hear = t.hear;
      t = std::move(next);
      std::string unread;
      playback_begin(playback, t, unread);  // unread: it plays with no highlights
      double at = p.want_at_s;
      if (p.want_live) {
        at = static_cast<double>(program_on_air(p, now_s).offset_ms) / 1000.0;
        playback.speed = 1;
        p.settle = true;
      }
      if (at > 0.5) playback.seek_ask = at;
      p.entry = p.cursor = got;
      return ProgramNews::opened;
    }
  }

  if (p.want >= 0 && p.fetching < 0) {
    const ge::tv::PlaylistEntry& e = walked(p).entries[static_cast<size_t>(p.want)];
    send(ge::tv::tv_get(e.sha256));
    p.fetching = p.want;
    p.fetching_in = p.in;
    line = "Loading " + ge::tv::playlist_title(e) + "...";
    return ProgramNews::loading;
  }
  return ProgramNews::none;
}

void program_ended(TvProgram& p, double now_s) {
  if (p.want >= 0 || p.entry < 0) return;
  if (p.in >= 0) {  // a picked playlist: the next along the order, and the page after the last
    if (p.at_end) return;
    if (!p.order.empty() && p.order.back() == p.entry) {
      p.at_end = true;
      p.browse = true;
      p.browse_cursor = p.in + (on_air(p) ? 1 : 0);
    } else {
      program_skip(p, 1);
    }
    return;
  }
  // Live to its end: the broadcast is at this entry's last moments or has just begun the next.
  const ge::tv::PlaylistAt on = program_on_air(p, now_s);
  const ge::tv::PlaylistEntry& e = walked(p).entries[static_cast<size_t>(p.entry)];
  const double slack_ms = kLiveEndSlackS * 1000;
  const int after = (p.entry + 1) % count_of(p);
  const bool live =
      (on.entry == p.entry && static_cast<double>(e.length_ms - on.offset_ms) < slack_ms) ||
      (on.entry == after && static_cast<double>(on.offset_ms) < slack_ms);
  if (live) {
    p.want = after;  // held to the broadcast's own entry when it is carried out
    p.want_at_s = 0;
    p.want_live = on.entry == after;
  } else {
    program_skip(p, 1);
  }
}

bool program_input(TvProgram& p, const Timedemo& t, const PlaybackInput& in, int w, int h,
                   double now_s) {
  if (nothing(p)) return false;
  const bool was_open = p.open, was_browse = p.browse;
  const Layout l = layout_of(p, w, h);
  const bool moved = in.x >= 0 && (in.x != p.pointer_x || in.y != p.pointer_y);
  p.pointer_x = in.x;
  p.pointer_y = in.y;
  bool any = moved || in.button;
  for (const bool down : in.pressed) any = any || down;
  if (any) p.shown_until = now_s + kStripShowS;
  const bool click = in.button && !p.was_button;
  p.was_button = in.button;
  const auto hit = [&](const gu::Rect& r) { return click && r.contains(in.x, in.y); };

  if (!p.shelf.empty() && (in.tapped(kKeyA) || hit(l.lists))) {
    p.browse = !p.browse;
    p.open = false;
    if (p.browse) p.browse_cursor = p.in >= 0 ? p.in + (on_air(p) ? 1 : 0) : 0;
  } else if (p.browse && in.tapped(kKeyEscape)) {
    p.browse = false;
  } else if (count_of(p) > 0 && (in.tapped(kKeyTab) || hit(l.list))) {
    p.open = !p.open;
    p.browse = false;
    if (p.open) p.cursor = std::max(p.entry, 0);
  } else if (p.open && in.tapped(kKeyEscape)) {
    p.open = false;
  }
  if (p.browse && was_browse) {
    const int rows = browse_rows(p);
    if (in.tapped(kKeyDown)) p.browse_cursor = std::min(p.browse_cursor + 1, rows - 1);
    if (in.tapped(kKeyUp)) p.browse_cursor = std::max(p.browse_cursor - 1, 0);
    int pick = in.tapped(kKeyEnter) ? p.browse_cursor : -1;
    for (int i = l.page_first; click && i < l.page_first + l.page_rows; i++)
      if (l.page_row(i).contains(in.x, in.y)) pick = i;
    if (pick >= 0 && pick < rows) {
      p.browse = false;
      if (on_air(p) && pick == 0) {
        program_go_live(p);
      } else {
        program_open_list(p, pick - (on_air(p) ? 1 : 0), 0, 0);
      }
    } else if (click && !l.page.contains(in.x, in.y) && !l.strip.contains(in.x, in.y) &&
               (p.entry >= 0 || p.want >= 0)) {
      p.browse = false;
    }
    return true;
  }
  if (p.browse) return true;
  if (count_of(p) == 0) return false;
  if (in.tapped(kKeyPeriod) || hit(l.next)) program_skip(p, 1);
  if (in.tapped(kKeyComma) || hit(l.prev)) program_skip(p, -1);
  if (in.tapped(kKeyS) || hit(l.shuffle)) program_shuffle(p, !p.shuffle);
  if (on_air(p) && (in.tapped(kKeyB) || hit(l.live)) && !program_live(p, t, now_s))
    program_go_live(p);
  if (p.open && was_open) {
    if (in.tapped(kKeyDown)) p.cursor = std::min(p.cursor + 1, count_of(p) - 1);
    if (in.tapped(kKeyUp)) p.cursor = std::max(p.cursor - 1, 0);
    int pick = in.tapped(kKeyEnter) ? p.cursor : -1;
    for (int i = l.first; click && i < l.first + l.rows; i++)
      if (l.row(i).contains(in.x, in.y)) pick = i;
    if (pick >= 0) {
      program_play(p, pick, 0);
      p.open = false;
    } else if (click && !l.panel.contains(in.x, in.y) && !l.strip.contains(in.x, in.y)) {
      p.open = false;
    }
  }
  return was_open || p.open;
}

void program_replays(TvProgram& p, const Timedemo& t, DemoPlayback& playback, double now_s) {
  DemoReplays& r = playback.replays;
  if (replay_on(r)) {
    if (r.on_air) p.replay_live = true;
    return;
  }
  if (std::exchange(p.replay_live, false) && p.want < 0) program_go_live(p);
  r.on_air = program_listed(p) && program_live(p, t, now_s);
}

bool program_strip_shown(const TvProgram& p, double now_s) {
  return !nothing(p) && (p.open || p.browse || now_s <= p.shown_until || p.entry < 0);
}

void program_draw(gu::DrawList& overlay, const TvProgram& p, const Timedemo& t, int w, int h,
                  double now_s) {
  if (nothing(p)) return;
  const Layout l = layout_of(p, w, h);
  const float s = l.s;
  const gu::Font& font = gu::ui_font();
  const bool live = program_live(p, t, now_s);
  const ge::tv::PlaylistAt on = program_on_air(p, now_s);
  const auto button = [&](const gu::Rect& r, std::string_view text, gu::Color plate) {
    overlay.rect(r, plate, 5 * s);
    overlay.text(font, 17 * s, r.x + r.w / 2, r.y + 21 * s, text, kInk, gu::Align::center);
  };
  const bool whole = program_strip_shown(p, now_s);
  if (!whole) {  // the badge alone: live, or not
    if (!on_air(p)) return;
    const gu::Rect r{l.live.x, l.live.y, font.advance(live ? "LIVE" : "NOT LIVE", 17 * s) + 20 * s,
                     l.live.h};
    button(r, live ? "LIVE" : "NOT LIVE", live ? kLive : kPlate);
    return;
  }
  overlay.rect(l.strip, kPlate, 8 * s);
  if (on_air(p)) button(l.live, live ? "LIVE" : "BACK TO LIVE", live ? kLive : kButton);
  button(l.prev, "< PREV", kButton);
  button(l.next, "NEXT >", kButton);
  button(l.shuffle, "SHUFFLE", p.shuffle ? kOn : kButton);
  button(l.list, "PLAYLIST", p.open ? kOn : kButton);
  if (l.lists.w > 0) button(l.lists, "PLAYLISTS", p.browse ? kOn : kButton);
  const int shown = p.want >= 0 ? p.want : p.entry;
  if (const ge::tv::PlaylistEntry* e = entry_of(p, shown)) {
    std::string words = std::to_string(shown + 1) + "/" + std::to_string(count_of(p)) + "  " +
                        ge::tv::playlist_title(*e);
    if (p.in >= 0) words = p.shelf[static_cast<size_t>(p.in)].title + "  " + words;
    if (p.want >= 0) words = "Loading " + words;
    overlay.text(font, 18 * s, l.title_x, l.baseline,
                 fitted(font, 18 * s, std::move(words), l.title_right - l.title_x), kInk);
  } else if (p.listing >= 0) {
    overlay.text(
        font, 18 * s, l.title_x, l.baseline,
        fitted(font, 18 * s, "Loading " + p.shelf[static_cast<size_t>(p.listing)].title + "...",
               l.title_right - l.title_x),
        kInk);
  }
  if (p.browse) {  // the Playlists page: the broadcast, then every playlist to browse
    overlay.rect(l.page, gu::hex(0x0c1014, 0.92f), 10 * s);
    overlay.text(font, 22 * s, l.page.x + 16 * s, l.page.y + 32 * s, "Playlists", kInk);
    overlay.text(font, 15 * s, l.page.right() - 16 * s, l.page.y + 31 * s,
                 "Up/Down  Enter plays  A closes", kDim, gu::Align::right);
    const int air = on_air(p) ? 1 : 0;
    for (int i = l.page_first; i < l.page_first + l.page_rows; i++) {
      const gu::Rect r = l.page_row(i);
      const bool pointed = r.contains(p.pointer_x, p.pointer_y);
      if (i == p.browse_cursor || pointed)
        overlay.rect(gu::inset(r, 2 * s), gu::hex(0xffffff, i == p.browse_cursor ? 0.16f : 0.08f),
                     5 * s);
      const bool broadcast = air == 1 && i == 0;
      const ge::tv::NamedPlaylist* n = broadcast ? nullptr : &p.shelf[static_cast<size_t>(i - air)];
      const bool playing = broadcast ? p.in < 0 && p.entry >= 0 : p.in == i - air;
      float right = r.right() - 16 * s;
      const size_t count = broadcast ? p.list.entries.size() : ge::tv::named_count(*n);
      const int64_t ms =
          broadcast ? ge::tv::playlist_round_ms(p.list) : ge::tv::named_length_ms(*n);
      const std::string size = std::to_string(count) + (count == 1 ? " recording" : " recordings") +
                               (ms > 0 ? "  " + clock_of(static_cast<double>(ms) / 1000.0) : "");
      right -=
          overlay.text(font, 16 * s, right, r.y + 24 * s, size, kDim, gu::Align::right) + 14 * s;
      float x = r.x + 18 * s;
      if (broadcast) {
        const float bw = font.advance("ON AIR", 13 * s) + 12 * s;
        overlay.rect({x, r.y + 9 * s, bw, 18 * s}, kLive, 4 * s);
        overlay.text(font, 13 * s, x + bw / 2, r.y + 22.5f * s, "ON AIR", kInk, gu::Align::center);
        x += bw + 10 * s;
      }
      overlay.text(font, 18 * s, x, r.y + 24 * s,
                   fitted(font, 18 * s, broadcast ? "The broadcast" : n->title, right - x),
                   playing ? gu::hex(0x6cc4ff) : kInk);
      const std::string under =
          broadcast ? "What everyone sees now, round and round" : n->description;
      overlay.text(font, 15 * s, r.x + 18 * s, r.y + 45 * s,
                   fitted(font, 15 * s, under, r.w - 36 * s), kDim);
    }
    return;
  }
  if (!p.open) return;

  overlay.rect(l.panel, gu::hex(0x0c1014, 0.92f), 10 * s);
  overlay.text(font, 22 * s, l.panel.x + 16 * s, l.panel.y + 32 * s,
               p.in >= 0 ? fitted(font, 22 * s, p.shelf[static_cast<size_t>(p.in)].title,
                                  l.panel.w - 290 * s)
                         : std::string("Playlist"),
               kInk);
  overlay.text(font, 15 * s, l.panel.right() - 16 * s, l.panel.y + 31 * s,
               "Up/Down  Enter plays  Tab closes", kDim, gu::Align::right);
  for (int i = l.first; i < l.first + l.rows; i++) {
    const ge::tv::PlaylistEntry& e = walked(p).entries[static_cast<size_t>(i)];
    const gu::Rect r = l.row(i);
    const bool pointed = r.contains(p.pointer_x, p.pointer_y);
    if (i == p.cursor || pointed)
      overlay.rect(gu::inset(r, 2 * s), gu::hex(0xffffff, i == p.cursor ? 0.16f : 0.08f), 5 * s);
    const float base = r.y + 23 * s;
    const gu::Color ink = i == p.entry ? gu::hex(0x6cc4ff) : kInk;
    overlay.text(font, 17 * s, r.x + 44 * s, base, std::to_string(i + 1), kDim, gu::Align::right);
    float right = r.right() - 16 * s;
    if (e.length_ms > 0)  // a demo source's recording is not known until it is fetched
      right -= overlay.text(font, 16 * s, right, base,
                            clock_of(static_cast<double>(e.length_ms) / 1000.0), kDim,
                            gu::Align::right) +
               14 * s;
    const std::string where = e.game.empty()  ? e.map
                              : e.map.empty() ? e.game
                                              : e.game + " " + e.map;
    if (!where.empty())
      right -= overlay.text(font, 16 * s, right, base, where, kDim, gu::Align::right) + 14 * s;
    if (p.in < 0 && i == on.entry) {  // what the broadcast shows now
      const float bw = font.advance("ON AIR", 13 * s) + 12 * s;
      right -= bw;
      overlay.rect({right, r.y + 8 * s, bw, 18 * s}, kLive, 4 * s);
      overlay.text(font, 13 * s, right + bw / 2, r.y + 21.5f * s, "ON AIR", kInk,
                   gu::Align::center);
      right -= 14 * s;
    }
    const float x = r.x + 56 * s;
    overlay.text(font, 17 * s, x, base, fitted(font, 17 * s, ge::tv::playlist_title(e), right - x),
                 ink);
  }
}

std::string program_share(const TvProgram& p, const Timedemo& t) {
  const ge::tv::PlaylistEntry* e = entry_of(p, p.entry);
  if (e == nullptr || !t.active) return {};
  const std::string moment = ge::tv::share_text(*e, t.timeline.t);
  return p.in >= 0 ? "list=" + p.shelf[static_cast<size_t>(p.in)].id + "&" + moment : moment;
}

}  // namespace shooters_edge::client
