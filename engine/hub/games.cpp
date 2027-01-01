// The hub's games, defined: their files opened and laid over, and the switch on the pages.
//
// ge:summary A hub's several games defined: files opened on a thread, the switch and its cookie
// ge:keywords hub games switch tabs cookie files opened fetched
// ge:skill net
// ge:test tests/hub_games_test.cpp
#include "hub/games.hpp"

#include <algorithm>
#include <utility>

#include "hub/content.hpp"
#include "hub/map_backends.hpp"
#include "hub/pages.hpp"
#include "hub/skin.hpp"
#include "hub/stills.hpp"

namespace ge::hub {

namespace fs = std::filesystem;

namespace {

constexpr std::string_view kCookie = "game";
constexpr int kCookieAgeS = 365 * 24 * 3600;
constexpr std::string_view kSwitched[] = {"/", "/players", "/demos", "/results", "/play"};

// The page of one match, by its path's beginning, and the list its tabs lead to.
constexpr std::pair<std::string_view, std::string_view> kMatchPages[] = {
    {"/watch/", "/"}, {"/join/", "/"}, {"/demo/", "/demos"}, {"/play/", "/play"}};

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return out;
}

std::string page_path(std::string_view target) {
  std::string path = target_path(target);
  while (path.size() > 1 && path.back() == '/') path.pop_back();
  return path;
}

// Whether the query says `game=` at all, with a value or without.
bool says_game(std::string_view target) {
  for (size_t at = target.find('?'); at != std::string_view::npos; at = target.find('&', at + 1)) {
    const std::string_view rest = target.substr(at + 1);
    if (rest == "game" || rest.rfind("game=", 0) == 0 || rest.rfind("game&", 0) == 0) return true;
  }
  return false;
}

fs::file_time_type maps_time(const std::string& dir) {
  std::error_code ec;
  const auto t = fs::last_write_time(fs::path(dir) / "maps", ec);
  return ec ? fs::file_time_type{} : t;
}

}  // namespace

bool mount_game_folder(vfs::SearchPath& sp, const fs::path& dir, std::string& error) {
  std::string why;
  if (!vfs::add_directory(&sp, dir.string(), "", &why)) {
    error = "the folder " + dir.filename().string() + " beside the viewer does not read: " + why;
    return false;
  }
  std::vector<fs::path> packs;
  std::error_code ec;
  for (fs::directory_iterator it(dir / "maps", ec), end; !ec && it != end; it.increment(ec)) {
    const std::string ext = lower(it->path().extension().string());
    std::error_code e2;
    if ((ext == ".pak" || ext == ".pk3") && it->is_regular_file(e2)) packs.push_back(it->path());
  }
  std::sort(packs.begin(), packs.end());
  for (const fs::path& p : packs) {
    if (!vfs::add_archive_file(&sp, p.string(), "", &why)) {
      error = "the map pack " + dir.filename().string() + "/maps/" + p.filename().string() +
              " beside the viewer does not read: " + why;
      return false;
    }
  }
  return true;
}

std::vector<std::string> maps_in(const vfs::SearchPath& files) {
  constexpr std::string_view kDir = "maps/", kExt = ".bsp";
  std::vector<std::string> maps;
  for (const vfs::Listed& l : vfs::list(files)) {
    const std::string n = lower(l.name);
    if (n.size() <= kDir.size() + kExt.size() || n.rfind(kDir, 0) != 0 ||
        n.compare(n.size() - kExt.size(), kExt.size(), kExt) != 0)
      continue;
    std::string name = n.substr(kDir.size(), n.size() - kDir.size() - kExt.size());
    if (map_name_ok(name)) maps.push_back(std::move(name));
  }
  std::sort(maps.begin(), maps.end());
  maps.erase(std::unique(maps.begin(), maps.end()), maps.end());
  return maps;
}

Games::~Games() {
  {
    const std::lock_guard<std::mutex> hold(lock_);
    stop_ = true;
  }
  if (worker_.joinable()) worker_.join();
}

void Games::start(const HubSpec& spec, const std::vector<std::string>& shown,
                  const std::string& content, const std::string& fetched_in, bool worker,
                  bool free) {
  free_ = free;
  for (const HubGame& g : spec.plays) {
    if (!shown.empty() && std::find(shown.begin(), shown.end(), g.id) == shown.end()) continue;
    games_.push_back(g);
    Held h;
    if (!fetched_in.empty()) h.fetched = fetched_dir(fetched_in, g.id);
    held_.push_back(std::move(h));
  }
  if (games_.empty()) return;
  if (worker) {
    worker_ = std::thread([this, content] { open_all(content); });
  } else {
    open_all(content);
  }
}

void Games::open_all(const std::string& content) {
  for (size_t i = 0; i < games_.size(); i++) {
    {
      const std::lock_guard<std::mutex> hold(lock_);
      if (stop_) return;
    }
    auto sp = std::make_shared<vfs::SearchPath>();
    std::string why;
    bool ok = games_[i].open && games_[i].open(content, *sp, why);
    if (!ok && free_) {
      sp = std::make_shared<vfs::SearchPath>();
      ok = true;
    }
    const std::lock_guard<std::mutex> hold(lock_);
    Held& h = held_[i];
    said_.push_back(games_[i].name +
                    (ok ? ": its own files opened, " + std::to_string(sp->files) + " in " +
                              std::to_string(sp->sources.size()) + " packs and folders"
                        : ": no files of its own to draw from: " + why));
    h.state = ok ? FilesState::open : FilesState::none;
    if (ok)
      h.own = std::move(sp);
    else
      h.why = why.empty() ? "This computer has no files of " + games_[i].name + "." : why;
  }
}

const HubGame* Games::find(std::string_view id) const {
  for (const HubGame& g : games_)
    if (g.id == id) return &g;
  return nullptr;
}

GameFiles Games::files(std::string_view id) const {
  const HubGame* g = find(id);
  GameFiles out;
  if (g == nullptr) {
    out.why = "This hub does not show that game.";
    return out;
  }
  const std::lock_guard<std::mutex> hold(lock_);
  Held& h = held_[static_cast<size_t>(g - games_.data())];
  if (h.state != FilesState::open) {
    out.state = h.state;
    out.why = h.why;
    return out;
  }
  // The fetched maps laid over the game's own files, again when one has come in.
  const fs::file_time_type at = h.fetched.empty() ? fs::file_time_type{} : maps_time(h.fetched);
  if (h.now.files == nullptr || at != h.fetched_at) {
    h.fetched_at = at;
    h.now.state = FilesState::open;
    h.now.files = h.own;
    if (at != fs::file_time_type{}) {
      auto over = std::make_shared<vfs::SearchPath>(*h.own);
      std::string why;
      // One that does not read (a map still being written) leaves the game's own files.
      if (mount_game_folder(*over, h.fetched, why)) h.now.files = std::move(over);
    }
    std::vector<std::string> maps = maps_in(*h.now.files);
    if (g->map_shown) std::erase_if(maps, [&](const std::string& m) { return !g->map_shown(m); });
    h.now.maps = std::make_shared<const std::vector<std::string>>(std::move(maps));
  }
  return h.now;
}

std::vector<std::string> Games::take_said() {
  const std::lock_guard<std::mutex> hold(lock_);
  return std::exchange(said_, {});
}

std::string Games::holding(std::string_view map) const {
  for (const HubGame& g : games_) {
    const GameFiles f = files(g.id);
    if (f.state == FilesState::open && std::binary_search(f.maps->begin(), f.maps->end(), map))
      return g.id;
  }
  return "";
}

std::string Games::only_holding(std::string_view map) const {
  std::string only;
  for (const HubGame& g : games_) {
    const GameFiles f = files(g.id);
    if (!f.maps || !std::binary_search(f.maps->begin(), f.maps->end(), map, std::less<>()))
      continue;
    if (!only.empty()) return "";
    only = g.id;
  }
  return only;
}

std::vector<const HubGame*> Games::offered(const Poller& p, const HubSpec& spec) const {
  std::vector<const HubGame*> out;
  for (size_t i = 0; i < games_.size(); i++) {
    bool on = false;
    {
      const std::lock_guard<std::mutex> hold(lock_);
      on = held_[i].state == FilesState::open;
    }
    for (size_t n = 0; !on && spec.game_of && n < p.nodes.size(); n++) {
      const HubNode& node = p.nodes[n];
      on = node.have && node.kind == net::NodeKind::game &&
           spec.game_of(node.status) == games_[i].id;
    }
    if (on) out.push_back(&games_[i]);
  }
  return out;
}

std::string picked_game(const HubSpec& spec, std::string_view target) {
  std::string id = query_param(target, kCookie);
  for (const HubGame& g : spec.plays)
    if (g.id == id) return id;
  return "";
}

bool switched_page(std::string_view target) {
  const std::string path = page_path(target);
  return std::find(std::begin(kSwitched), std::end(kSwitched), path) != std::end(kSwitched);
}

std::string remembered_target(const Games& games, std::string_view target,
                              std::string_view cookies) {
  std::string out(target);
  if (games.list().empty() || !switched_page(target) || says_game(target)) return out;
  while (!cookies.empty()) {
    const size_t end = cookies.find(';');
    std::string_view one = cookies.substr(0, end);
    cookies = end == std::string_view::npos ? std::string_view() : cookies.substr(end + 1);
    while (!one.empty() && one.front() == ' ') one.remove_prefix(1);
    const size_t eq = one.find('=');
    if (eq == std::string_view::npos || one.substr(0, eq) != kCookie) continue;
    const HubGame* g = games.find(one.substr(eq + 1));  // only a game of this hub is written back
    if (g != nullptr) out += (out.find('?') == std::string::npos ? "?game=" : "&game=") + g->id;
    break;
  }
  return out;
}

void switch_on(Answer& page, const Games& games, const Poller& p, const HubSpec& spec,
               std::string_view target, const Stills* stills) {
  if (games.list().empty() || page.type != "text/html") return;
  std::string path = page_path(target);
  const bool list = switched_page(target);
  if (!list) {
    const auto* const of = std::find_if(std::begin(kMatchPages), std::end(kMatchPages),
                                        [&](const auto& m) { return path.rfind(m.first, 0) == 0; });
    if (of == std::end(kMatchPages)) return;
    path = of->second;
  }
  std::string on = list ? picked_game(spec, target) : page.game;
  if (games.find(on) == nullptr) on.clear();
  if (list) page.vary_cookie = true;
  if (list && says_game(target))
    page.cookie = std::string(kCookie) + "=" + on +
                  "; Path=/; SameSite=Lax; Max-Age=" + std::to_string(on.empty() ? 0 : kCookieAgeS);
  std::string& h = page.body;
  const size_t bar = h.find("<header>"), end = h.find("</header>\n");
  if (bar == std::string::npos || end == std::string::npos) return;
  // The row: the games offered, and the one picked though it has nothing to offer now.
  std::vector<const HubGame*> tabs = games.offered(p, spec);
  if (!on.empty() &&
      std::none_of(tabs.begin(), tabs.end(), [&](const HubGame* g) { return g->id == on; }))
    tabs.push_back(games.find(on));
  if (tabs.size() > 1 || !on.empty()) {
    const auto tab = [&](const std::string& id, const std::string& word) {
      return "<a href=\"" + path + "?game=" + html_escape(id) + "\"" +
             (id == on && (list || !on.empty()) ? " class=\"on\" aria-current=\"true\"" : "") +
             ">" + html_escape(word) + "</a>";
    };
    std::string row = "<nav class=\"games\" aria-label=\"Game\">" + tab("", "All games");
    for (const HubGame* g : tabs) row += tab(g->id, g->name);
    h.insert(end + 10, row + "</nav>\n");
  }
  if (!list || on.empty()) return;
  // The bar's links to the other switched pages keep the game.
  std::string head = h.substr(bar, end - bar);
  for (const std::string_view to : kSwitched) {
    const std::string link = "href=\"" + std::string(to) + "\"";
    const std::string kept = "href=\"" + std::string(to) + "?game=" + on + "\"";
    for (size_t at = head.find(link); at != std::string::npos; at = head.find(link, at + 1))
      head.replace(at, link.size(), kept);
  }
  h.replace(bar, end - bar, head);
  if (stills != nullptr && stills->skin(on) != nullptr && h.find("<html class=\"skin") == h.npos)
    wear_page(h, on);
}

}  // namespace ge::hub
