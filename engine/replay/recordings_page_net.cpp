// The recordings page's half about the net: the player's sites asked as the page opens, their
// recordings in the list, one fetched when something is asked of it and that done once it is here,
// and an address typed in the folders' list.
//
// ge:summary The recordings page's sites on the net: rows, fetch, progress, addresses typed
// ge:keywords recordings-page demos-page demo_sources add-from-the-net fetch-and-play progress
// ge:keywords address-typed net-recordings
// ge:skill ui replay net
// ge:test tests/replay_recordings_page_net_test.cpp
#include <algorithm>
#include <chrono>
#include <utility>

#include "replay/recordings_page_state.hpp"

namespace ge::replay {

namespace {

constexpr size_t kMostAddress = 200;  // bytes
constexpr double kStillS = 1;         // a search stands this long before a site is asked for it

double seconds() {
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// "3.4 MB"; what is small in KB.
std::string size_words(uint64_t bytes) {
  if (bytes < 1'000'000) return std::to_string((bytes + 999) / 1000) + " KB";
  const uint64_t tenths = (bytes + 50'000) / 100'000;
  return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10) + " MB";
}

}  // namespace

const std::string& RecordingsPage::address() const { return st_->address; }
bool RecordingsPage::takes_sites() const { return st_->setup.net != nullptr; }
bool RecordingsPage::asking_the_net() const {
  return st_->setup.net != nullptr && st_->setup.net->asking();
}

int RecordingsPage::State::site_of(const RecordingFacts& f) const {
  return setup.net != nullptr ? setup.net->site_of(f.path) : -1;
}

std::string RecordingsPage::State::says_of(const NetSite& site) {
  switch (site.state) {
    case NetSite::State::asking:
      return "ASKING";
    case NetSite::State::failed:
      return "NO ANSWER";
    case NetSite::State::listed:
      return std::to_string(site.count) + (site.count == 1 ? " DEMO" : " DEMOS");
    case NetSite::State::idle:
      break;
  }
  return "ON THE NET";
}

// Whether a row of the net's stands in `place`. One fetched since the game began is a file here: it
// stands among them only until the library has it.
bool RecordingsPage::State::listed(const RecordingFacts& f, const Place& place) const {
  const int site = site_of(f);
  if (site >= 0) {
    if (!place.folder.empty()) return false;
    return place.site.empty() || setup.net->sites()[static_cast<size_t>(site)].shown == place.site;
  }
  if (!place.site.empty()) return false;
  return std::none_of(read->list.begin(), read->list.end(),
                      [&](const RecordingRef& r) { return r->facts.path == f.path; });
}

void RecordingsPage::State::ask_net() {
  net = std::make_shared<RecordingRows>();
  if (setup.net == nullptr) return;
  setup.net->open(seconds());
  net = setup.net->rows();
}

void RecordingsPage::State::take_net() {
  if (setup.net == nullptr) return;
  if (words != still_words) {
    still_words = words;
    still_s = seconds();
  } else if (!words.empty() && seconds() - still_s >= kStillS) {
    setup.net->look_for(words);
  }
  setup.net->step();
  if (view == RecordingsView::folders) list_folders();
  auto now = setup.net->rows();
  if (now->number == net->number) return;
  // The row picked is looked up in the list it is of, so that one goes last.
  const std::string kept = at < found.size() ? facts(found[at]).path : std::string();
  const std::string file = setup.net->file_of(kept);
  net = std::move(now);
  found.clear();
  find();
  for (const std::string& path : {kept, file})
    if (const size_t i = place_of(path); !path.empty() && i < found.size()) at = i;
}

// True when the recording is still on the net: it is fetched, and what was asked of it is done
// then.
bool RecordingsPage::State::wants_file(const RecordingFacts& f, char letter, RecordingStart from) {
  if (!on_the_net(f)) return false;
  wish = {.path = f.path, .letter = letter, .start = std::move(from)};
  setup.net->fetch(f.path);
  return true;
}

// The wish done, when its file is here and the player has not gone on to another.
RecordingsResult RecordingsPage::State::grant() {
  if (wish.path.empty() || setup.net == nullptr) return RecordingsResult::none;
  const NetFetch now = setup.net->fetching(wish.path);
  const std::string file = setup.net->file_of(wish.path);
  if (file.empty()) {
    if (now.state == NetFetch::State::failed) wish = {};  // the foot tells why
    return RecordingsResult::none;
  }
  const RecordingFacts* f = picked();
  const bool stays = f != nullptr && (f->path == wish.path || f->path == file) &&
                     focus == Focus::rows &&
                     (view == RecordingsView::list || view == RecordingsView::board);
  if (stays && f->path != file) return RecordingsResult::none;  // its new row is being made
  const Wish asked = std::exchange(wish, {});
  if (!stays) return RecordingsResult::none;
  return asked.letter == 0 ? play(found[at], asked.start) : press_letter(asked.letter);
}

std::string RecordingsPage::State::net_foot(const RecordingFacts* f) const {
  if (setup.net == nullptr) return {};
  if (view == RecordingsView::folders) {
    const size_t first = folders.size() - sites();
    if (folder_at < first || folder_at >= folders.size()) return {};
    const NetSite& s = setup.net->sites()[folder_at - first];
    if (s.state != NetSite::State::failed) return {};
    return "The demos at " + s.shown + " could not be listed: " + s.why;
  }
  const int site = f != nullptr ? site_of(*f) : -1;
  if (site < 0) return {};
  const NetFetch now = setup.net->fetching(f->path);
  switch (now.state) {
    case NetFetch::State::waiting:
      return "Waiting for another demo to be fetched.";
    case NetFetch::State::coming:
      return "Fetching it: " + size_words(now.received) +
             (now.total > 0 ? " of " + size_words(now.total) : "");
    case NetFetch::State::failed:
      return "It could not be fetched: " + now.why + ". ENTER tries again.";
    case NetFetch::State::none:
      break;
  }
  return {};
}

// An address being typed for a new site, or in place of the one picked.
RecordingsResult RecordingsPage::State::press_address(const RecordingsInput& in) {
  if (in.back) {
    focus = Focus::rows;
    return RecordingsResult::none;
  }
  if (in.accept) {
    std::string why;
    const size_t first = folders.size() - sites();
    const size_t i = folder_at < folders.size() ? folder_at - first : sites();
    if (!setup.net->change_site(i, address, why)) {
      note = why;
      return RecordingsResult::none;
    }
    focus = Focus::rows;
    list_folders();
    folder_at = first + i;
    return RecordingsResult::none;
  }
  if (in.up || in.down) {
    const std::vector<KnownSite> known = setup.net->known();
    if (known.empty()) return RecordingsResult::none;
    const size_t n = known.size();
    known_at = known_at >= n ? (in.up ? n - 1 : 0) : (known_at + (in.up ? n - 1 : 1)) % n;
    address = known[known_at].words;
    note = known[known_at].what;
    return RecordingsResult::none;
  }
  if (in.remove) address.clear();
  if (in.erase) drop_letter(address);
  for (const char c : in.typed)
    if (static_cast<unsigned char>(c) >= ' ' && address.size() < kMostAddress) address += c;
  return RecordingsResult::none;
}

}  // namespace ge::replay
