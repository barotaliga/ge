// The maps' stills, cached on disk by the game's key, drawn on a worker (stills.hpp).
//
// ge:summary The maps' stills: the cache by key, the worker, the card and still routes
// ge:keywords hub stills cache key worker still_name_ok stills_answer card-route still-route
// ge:skill net
// ge:test tests/hub_card_test.cpp
#include "hub/stills.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <system_error>

#include "capture/jpeg.hpp"
#include "hub/api.hpp"
#include "hub/fine_sheet.hpp"
#include "lab/png.hpp"
#include "net/address.hpp"

namespace ge::hub {

namespace fs = std::filesystem;
namespace gn = ge::net;

constexpr int kStillQuality = 92;

struct Stills::Entry {
  enum class State : uint8_t { asked, ready, none } state = State::asked;
  std::string key;
  std::shared_ptr<const CardPicture> picture;
  std::vector<uint8_t> file;
};

namespace {
// The pixels of a kept still; null when the file is not a picture.
std::shared_ptr<const CardPicture> decoded(const std::vector<uint8_t>& file) {
  std::string error;
  auto pic = capture::decode_jpeg(file, error);
  if (!pic) return nullptr;
  auto out = std::make_shared<CardPicture>();
  out->width = pic->width;
  out->height = pic->height;
  out->rgba = std::move(pic->rgba);
  return out;
}

// Of a skin's letters and pictures; never 0.
size_t pictures_digest(const GameSkin& skin) {
  size_t h = 1;
  const auto add = [&h](const CardPicture& p) {
    const std::string_view bytes(reinterpret_cast<const char*>(p.rgba.data()), p.rgba.size());
    h = h * 31 + std::hash<std::string_view>{}(bytes) + static_cast<size_t>(p.width);
  };
  add(skin.letters);
  for (const auto& [name, picture] : skin.pictures) add(picture);
  return std::max<size_t>(h, 1);
}
// A still kept by an earlier run: its bytes when it is a whole JPEG or PNG (its first and last
// marks are there), read without decoding so a page asking for a hundred does not wait. Empty:
// none.
std::vector<uint8_t> kept(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  std::vector<uint8_t> b;
  if (path.empty() || !in) return b;
  b.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  const size_t n = b.size();
  const bool jpeg = n > 4 && b[0] == 0xff && b[1] == 0xd8 && b[n - 2] == 0xff && b[n - 1] == 0xd9;
  const bool png = n > 20 && b[0] == 0x89 && b[1] == 'P' && b[n - 8] == 'I' && b[n - 7] == 'E';
  if (!jpeg && !png) b.clear();
  return b;
}

}  // namespace

bool still_name_ok(std::string_view name) {
  if (name.empty() || name.size() > 64 || name.find("..") != std::string_view::npos) return false;
  if (name.front() == '.') return false;
  for (const char c : name) {
    const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                    c == '_' || c == '-' || c == '+' || c == '.';
    if (!ok) return false;
  }
  return true;
}

Stills::Stills(const HubStills& game, StillsConfig config)
    : game_(game), config_(std::move(config)) {}

Stills::~Stills() {
  {
    std::lock_guard<std::mutex> l(mu_);
    stop_ = true;
  }
  wake_.notify_all();
  if (worker_.joinable()) worker_.join();
}

void Stills::wake_locked() const {
  if (config_.thread && !worker_.joinable())
    worker_ = std::thread([this] { const_cast<Stills*>(this)->work(); });
  wake_.notify_one();
}

StillState Stills::ask(std::string_view game, std::string_view map, bool later) const {
  if (!game_.render || !still_name_ok(game) || !still_name_ok(map)) return StillState::lacking;
  const std::string id = std::string(game) + "/" + std::string(map);
  std::lock_guard<std::mutex> l(mu_);
  auto it = entries_.find(id);
  if (it == entries_.end()) {
    if (game_.key && !holds_locked(game, map)) return StillState::lacking;
    it = entries_.emplace(id, std::make_shared<Entry>()).first;
    if (game_.key) {
      const std::string& key = held_.at(id).key;
      if (std::vector<uint8_t> file = kept(file_of(id, key)); !file.empty()) {
        it->second->key = key;
        it->second->file = std::move(file);
        it->second->state = Entry::State::ready;
        return StillState::ready;
      }
    }
    (later ? later_ : queue_).push_back(id);
    wake_locked();
    return StillState::waiting;
  }
  // Asked for now, and still behind: moved up.
  if (!later && std::erase(later_, id) != 0) queue_.push_back(id);
  switch (it->second->state) {
    case Entry::State::ready:
      return StillState::ready;
    case Entry::State::asked:
      return StillState::waiting;
    case Entry::State::none:
      break;
  }
  return StillState::lacking;
}

std::shared_ptr<const CardPicture> Stills::still(std::string_view game,
                                                 std::string_view map) const {
  if (ask(game, map) != StillState::ready) return nullptr;
  std::lock_guard<std::mutex> l(mu_);
  Entry& e = *entries_.at(std::string(game) + "/" + std::string(map));
  if (!e.picture) e.picture = decoded(e.file);
  return e.picture;
}

std::vector<uint8_t> Stills::still_file(std::string_view game, std::string_view map) const {
  if (ask(game, map) != StillState::ready) return {};
  std::lock_guard<std::mutex> l(mu_);
  auto it = entries_.find(std::string(game) + "/" + std::string(map));
  return it == entries_.end() ? std::vector<uint8_t>() : it->second->file;
}

bool Stills::left_out(std::string_view game) const {
  return std::find(config_.left_out.begin(), config_.left_out.end(), game) !=
         config_.left_out.end();
}

const CardLook* Stills::look(std::string_view game) const {
  if (!game_.look || !still_name_ok(game) || left_out(game)) return nullptr;
  std::lock_guard<std::mutex> l(mu_);
  auto it = looks_.find(std::string(game));
  if (it == looks_.end()) {
    auto look = std::make_unique<CardLook>();
    if (!game_.look(config_.content, game, *look) || look->charset.width < 16) look.reset();
    it = looks_.emplace(std::string(game), std::move(look)).first;
  }
  return it->second.get();
}

const GameSkin* Stills::skin(std::string_view game) const {
  if (!game_.skin || !still_name_ok(game) || left_out(game)) return nullptr;
  const CardLook* board = look(game);
  std::lock_guard<std::mutex> l(mu_);
  auto it = skins_.find(std::string(game));
  if (it == skins_.end()) {
    auto skin = std::make_unique<GameSkin>();
    if (!game_.skin(config_.content, game, *skin)) {
      skin.reset();
    } else if (skin->letters.width < 16 && board != nullptr) {
      skin->letters = board->charset;
    }
    if (skin && skin->letters.width < 16) skin.reset();
    it = skins_.emplace(std::string(game), std::move(skin)).first;
  }
  if (!it->second || !game_.fine_skin) return it->second.get();
  const auto now = std::chrono::steady_clock::now();
  const auto [at, first] = fine_.try_emplace(std::string(game));
  Fine& f = at->second;
  if (!f.done && !f.queued && (first || now - f.asked >= std::chrono::seconds(config_.lacking_s))) {
    f.queued = true;
    letters_.emplace_back(game);
    wake_locked();
  }
  return f.skins.empty() ? it->second.get() : f.skins.back().get();
}

bool Stills::fine_awaited(std::string_view game) const {
  if (skin(game) == nullptr) return false;
  std::lock_guard<std::mutex> l(mu_);
  const auto it = fine_.find(std::string(game));
  return it != fine_.end() && !it->second.done;
}

bool Stills::holds(std::string_view game, std::string_view map) const {
  if (!game_.key || !still_name_ok(game) || !still_name_ok(map)) return false;
  std::lock_guard<std::mutex> l(mu_);
  return holds_locked(game, map);
}

bool Stills::holds_locked(std::string_view game, std::string_view map) const {
  if (left_out(game)) return false;
  const auto now = std::chrono::steady_clock::now();
  const auto [it, fresh] = held_.try_emplace(std::string(game) + "/" + std::string(map));
  Held& h = it->second;
  if (fresh || (!h.held && now - h.asked >= std::chrono::seconds(config_.lacking_s))) {
    h.key = game_.key(config_.content, game, map, config_.width, config_.height);
    h.held = !h.key.empty();
    h.asked = now;
  }
  return h.held;
}

int Stills::made() const {
  std::lock_guard<std::mutex> l(mu_);
  return made_;
}

int Stills::refused() const {
  std::lock_guard<std::mutex> l(mu_);
  return refused_;
}

// Where a map's still is kept: `id` is "<game>/<map>".
std::string Stills::file_of(const std::string& id, const std::string& key) const {
  return still_name_ok(key)
             ? (fs::path(config_.cache) / (id + "-" + key + (config_.png ? ".png" : ".jpg")))
                   .string()
             : std::string();
}

// One still: the kept file when its key matches, else drawn and kept (the old keys deleted).
bool Stills::make(Entry& e, const std::string& game, const std::string& map) {
  const std::string key = game_.key
                              ? game_.key(config_.content, game, map, config_.width, config_.height)
                              : std::string();
  if (key.empty() || !still_name_ok(key)) return false;
  std::error_code ec;
  const fs::path dir = fs::path(config_.cache) / game;
  const fs::path file = file_of(game + "/" + map, key);
  std::vector<uint8_t> bytes;
  if (!config_.png) {
    if (std::ifstream in(file, std::ios::binary); in)
      bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
  }
  std::string error;
  if (!bytes.empty() && decoded(bytes)) {
    e.key = key;
    e.file = std::move(bytes);
    return true;
  }
  CardPicture pic;
  std::unique_lock<std::mutex> turn;
  if (config_.turn) turn = std::unique_lock<std::mutex>(*config_.turn);
  if (!game_.render(config_.content, game, map, config_.width, config_.height, pic, error) ||
      pic.width <= 0 || pic.rgba.size() != size_t(pic.width) * size_t(pic.height) * 4) {
    std::fprintf(stderr, "hub: the still of %s (%s) was not drawn: %s; next: check --content=%s\n",
                 map.c_str(), game.c_str(), error.empty() ? "no picture" : error.c_str(),
                 config_.content.c_str());
    return false;
  }
  if (turn) turn.unlock();
  bytes = config_.png ? lab::encode_png_rgb(pic.width, pic.height, pic.rgba)
                      : capture::encode_jpeg(pic.width, pic.height, pic.rgba, kStillQuality, false);
  fs::create_directories(dir, ec);
  // The map's older stills (another key: another map file or another renderer) go.
  for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
    const std::string name = it->path().filename().string();
    if (name.rfind(map + "-", 0) == 0 && name.size() == map.size() + 1 + key.size() + 4 &&
        it->path() != file)
      fs::remove(it->path(), ec);
  }
  const fs::path part = dir / (map + "-" + key + ".part");
  if (std::ofstream out(part, std::ios::binary); out) {
    out.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    out.close();
    if (out) {
      fs::rename(part, file, ec);
    } else {  // a full disk: no half picture is kept
      fs::remove(part, ec);
      ec = std::make_error_code(std::errc::io_error);
    }
  }
  if (ec)
    std::fprintf(stderr, "hub: the still %s was not kept: %s; next: check --stills=%s\n",
                 file.string().c_str(), ec.message().c_str(), config_.cache.c_str());
  e.key = key;
  e.file = std::move(bytes);
  return true;
}

void Stills::make_letters(const std::string& game) {
  auto fine = std::make_unique<GameSkin>();
  size_t had = 0;
  {
    std::lock_guard<std::mutex> l(mu_);
    *fine = *skins_.at(game);
    had = fine_.at(game).digest;
  }
  bool more = false;
  const bool finer = game_.fine_skin(config_.content, game, *fine, more);
  const size_t digest = finer ? pictures_digest(*fine) : had;
  if (digest != had) pack_fine_skin(*fine);  // the same again is not taken again
  std::lock_guard<std::mutex> l(mu_);
  Fine& f = fine_.at(game);
  if (digest != had) {
    fine->fine = static_cast<int>(f.skins.size()) + 1;
    f.skins.push_back(std::move(fine));
    f.digest = digest;
  }
  f.done = finer && !more;
  f.queued = false;
  f.asked = std::chrono::steady_clock::now();
}

int Stills::make_waiting() {
  int n = 0;
  for (;;) {
    std::string id;
    std::shared_ptr<Entry> e;
    std::string letters;
    {
      std::lock_guard<std::mutex> l(mu_);
      if (!letters_.empty() && !stop_) {
        letters = letters_.front();
        letters_.erase(letters_.begin());
      }
    }
    if (!letters.empty()) {
      make_letters(letters);
      continue;
    }
    {
      std::lock_guard<std::mutex> l(mu_);
      std::vector<std::string>& from = queue_.empty() ? later_ : queue_;
      if (from.empty() || stop_) return n;
      id = from.front();
      from.erase(from.begin());
      e = entries_[id];
    }
    const size_t slash = id.find('/');
    Entry made;
    const bool ok = make(made, id.substr(0, slash), id.substr(slash + 1));
    std::lock_guard<std::mutex> l(mu_);
    if (ok) {
      made.state = Entry::State::ready;
      *e = std::move(made);
      made_++;
    } else {
      e->state = Entry::State::none;
      refused_++;
    }
    n++;
  }
}

void Stills::work() {
  for (;;) {
    {
      std::unique_lock<std::mutex> l(mu_);
      wake_.wait(l,
                 [&] { return stop_ || !letters_.empty() || !queue_.empty() || !later_.empty(); });
      if (stop_) return;
    }
    make_waiting();
  }
}

bool stills_answer(const Poller& p, const HubSpec& spec, const Stills* stills,
                   std::string_view path, Answer& out) {
  const std::string_view kCard = "/card/", kStill = "/still/";
  if (stills == nullptr) return false;
  if (path.rfind(kCard, 0) == 0 && path.size() > kCard.size() + 4 &&
      path.substr(path.size() - 4) == ".jpg") {
    gn::Address a;
    const std::string addr(path.substr(kCard.size(), path.size() - kCard.size() - 4));
    const HubNode* n = gn::parse_address(addr, a) ? poller_find(p, a) : nullptr;
    if (n == nullptr || !n->have) return false;
    const std::string game = spec.stills.game_of ? spec.stills.game_of(n->status) : std::string();
    const CardLook* look = stills->look(game);
    if (look == nullptr) return false;
    const auto still = stills->still(game, n->status.map);
    const CardPicture none;
    const CardPicture card = compose_card(spec, n->status, *look, still ? *still : none,
                                          stills->config().width, stills->config().height);
    out = Answer{};
    out.type = "image/jpeg";
    const std::vector<uint8_t> jpg = card_jpeg(card);
    out.body.assign(jpg.begin(), jpg.end());
    out.max_age_s = 2;  // the board is live; the page asks again by the record's change count
    return true;
  }
  if (path.rfind(kStill, 0) == 0 && path.size() > kStill.size() + 4 &&
      path.substr(path.size() - 4) == ".jpg") {
    const std::string_view rest = path.substr(kStill.size(), path.size() - kStill.size() - 4);
    const size_t slash = rest.find('/');
    if (slash == std::string_view::npos) return false;
    const std::vector<uint8_t> file =
        stills->still_file(rest.substr(0, slash), rest.substr(slash + 1));
    if (file.empty()) return false;
    out = Answer{};
    out.type = "image/jpeg";
    out.body.assign(file.begin(), file.end());
    out.max_age_s = 3600;
    return true;
  }
  return false;
}

}  // namespace ge::hub
