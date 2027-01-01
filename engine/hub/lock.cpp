// The hub's half of the lock, defined (lock.hpp).
//
// ge:summary The hub's lock defined: the key file, visits opened and forgotten, keys handed out
// ge:keywords hub lock visit unlock lock-key keys-of-a-list ticket pace decoy
// ge:skill net
// ge:test tests/hub_lock_test.cpp
#include "hub/lock.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/replace_file.hpp"
#include "hub/content.hpp"
#include "hub/content_files.hpp"
#include "net/token.hpp"
#include "vfs/pak.hpp"
#include "web/file_list.hpp"
#include "web/file_pak.hpp"
#include "web/lock.hpp"

namespace ge::hub {

namespace fs = std::filesystem;

namespace {

struct Nonce {
  uint8_t bytes[net::kNonceBytes];
  Nonce() { net::os_random_bytes(bytes, sizeof bytes); }
};

void refuse(Answer& out, int code, const char* why) {
  out.code = code;
  out.body = std::string(why) + "\n";
}

}  // namespace

bool Lock::open(const std::string& archive_dir, std::string& error) {
  if (archive_dir.empty()) {
    net::os_random_bytes(master_.data(), master_.size());
    return true;
  }
  const fs::path path = fs::path(archive_dir) / "lock.key";
  std::vector<uint8_t> bytes;
  if (read_file(path, bytes)) {
    std::string text(bytes.begin(), bytes.end()), why;
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) text.pop_back();
    if (net::key_from_hex(text, master_, why)) return true;
    error = path.string() + ": " + why +
            "; next: put the key file back, or delete it for a new key (visitors then download "
            "their files once more)";
    return false;
  }
  net::os_random_bytes(master_.data(), master_.size());
  std::error_code ec;
  fs::create_directories(path.parent_path(), ec);
  std::string why;
  if (core::replace_file(path.string(), net::key_to_hex(master_) + "\n", &why,
                         core::FileGuard::kOwnerOnly))
    return true;
  error = "the lock's key could not be kept: " + why + "; next: make " + archive_dir + " writable";
  return false;
}

net::Key Lock::key_of(const net::Key& id) const {
  std::string text = "ge-lock1";
  text.append(master_.begin(), master_.end());
  text.append(id.begin(), id.end());
  const net::Key key = net::digest(text);
  net::wipe(text.data(), text.size());
  return key;
}

net::Key Lock::decoy_of(const net::Key& id) const {
  net::Key key = key_of(id);
  std::string text = "ge-lock0";
  text.append(key.begin(), key.end());
  key = net::digest(text);
  net::wipe(text.data(), text.size());
  return key;
}

// Each file of the pak under its own key, as it is sent alone: the page keeps it so.
void Lock::lock_pak(Answer& a) const {
  const std::span<const uint8_t> pak(reinterpret_cast<const uint8_t*>(a.body.data()),
                                     a.body.size());
  std::vector<std::span<const uint8_t>> files;
  std::string error;
  std::vector<std::pair<std::string, std::vector<uint8_t>>> locked;
  bool ok = web::split_pak(pak, a.locks, files, error);
  for (size_t i = 0; ok && i < files.size(); i++) {
    net::Key id;
    ok = web::lock_id(a.locks[i], id);
    if (!ok) break;
    const std::string one =
        web::lock_file({reinterpret_cast<const char*>(files[i].data()), files[i].size()}, id,
                       key_of(id), Nonce().bytes);
    locked.emplace_back(web::pak_name(a.locks[i]), std::vector<uint8_t>(one.begin(), one.end()));
  }
  std::vector<uint8_t> out;
  if (!ok || !vfs::write_pak(locked, &out, &error)) {  // never sent open
    a = {};
    refuse(a, 503, "the files could not be locked");
    return;
  }
  a.body.assign(out.begin(), out.end());
}

void Lock::lock(Answer& a) const {
  net::Key id;
  if (a.code == 200 && !a.locks.empty()) return lock_pak(a);
  if (a.code != 200 || !web::lock_id(a.lock, id)) return;
  a.body = web::lock_file(a.body, id, key_of(id), Nonce().bytes);
}

namespace {

constexpr size_t kTicketHead = 16 + 32 + 64;  // its time, a random number, the pack: hex
constexpr size_t kTicketMac = 32;

std::string hex_of(uint64_t v) {
  std::string out(16, '0');
  for (size_t i = 16; i-- > 0; v >>= 4) out[i] = "0123456789abcdef"[v & 15];
  return out;
}

bool is_hex(std::string_view s) {
  return std::all_of(s.begin(), s.end(),
                     [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); });
}

}  // namespace

std::string Lock::mac_of(std::string_view head) const {
  std::string text = "ge-ticket1";
  text.append(master_.begin(), master_.end());
  text += head;
  const std::string mac = net::key_to_hex(net::digest(text)).substr(0, kTicketMac);
  net::wipe(text.data(), text.size());
  return mac;
}

std::string Lock::ticket(std::string_view pack, int64_t now_s) const {
  net::Key random;
  net::os_random_bytes(random.data(), random.size());
  std::string t = hex_of(static_cast<uint64_t>(now_s)) + net::key_to_hex(random).substr(0, 32);
  t += pack.size() == 64 && is_hex(pack) ? std::string(pack) : std::string(64, '0');
  return t + mac_of(t);
}

Lock::Ticket Lock::take_ticket(const std::string& text, int64_t now_s, std::string& pack) {
  if (text.size() != kTicketHead + kTicketMac || !is_hex(text)) return Ticket::none;
  const std::string mac = mac_of(std::string_view(text).substr(0, kTicketHead));
  int differ = 0;
  for (size_t i = 0; i < kTicketMac; i++) differ |= mac[i] ^ text[kTicketHead + i];
  if (differ != 0) return Ticket::none;
  uint64_t made = 0;
  for (const char c : std::string_view(text).substr(0, 16))
    made = made << 4 | static_cast<uint64_t>(c <= '9' ? c - '0' : c - 'a' + 10);
  const int64_t over_s = static_cast<int64_t>(made) + kTicketS;
  std::erase_if(used_, [&](const auto& u) { return u.second <= now_s; });
  if (now_s >= over_s || !used_.emplace(text, over_s).second) return Ticket::over;
  pack = text.substr(48, 64);
  if (pack == std::string(64, '0')) pack.clear();
  return Ticket::good;
}

int64_t Lock::wait_for(Visit& v, const std::string& pack, const std::string& from, int64_t now_s,
                       bool& hour) {
  hour = false;
  if (v.packs.count(pack) != 0) return 0;
  // A page that names no pack (a live match) has its first at once.
  const bool own = pack == v.own || (v.own.empty() && v.packs.empty());
  if (!own && now_s - v.last_s < kPaceS) return kPaceS - (now_s - v.last_s);
  if (maps_an_hour > 0 && !from.empty()) {
    if (sent_.size() >= kMostSenders && sent_.count(from) == 0) sent_.erase(sent_.begin());
    auto& given = sent_[from];
    std::erase_if(given, [&](const auto& g) { return now_s - g.second >= kHourS; });
    if (given.count(pack) == 0 && given.size() >= static_cast<size_t>(maps_an_hour)) {
      hour = true;
      int64_t first = now_s;
      for (const auto& [name, at] : given) first = std::min(first, at);
      return kHourS - (now_s - first);
    }
    given.emplace(pack, now_s);
  }
  v.packs.insert(pack);
  v.last_s = now_s;
  return 0;
}

bool Lock::beside_viewer(std::string_view sha) const {
  std::error_code ec;
  if (viewer_dir.empty()) return false;
  for (fs::directory_iterator it(viewer_dir, ec), end; !ec && it != end; it.increment(ec))
    if (web::viewer_lock_id(it->path().filename().string()) == sha) return true;
  return false;
}

bool Lock::answer(std::string_view path, const UnlockAsk& ask, const std::string& dir,
                  int64_t now_s, Answer& out) {
  if (path.rfind(web::kUnlockPath, 0) != 0) return false;
  out = {};
  out.type = "text/plain; charset=utf-8";
  out.own_page = true;
  std::erase_if(visits_, [&](const auto& v) { return now_s - v.second.opened_s >= kVisitS; });
  if (path == web::visit_url()) {
    net::Key page;
    if (!web::lock_id(ask.visitor, page)) {
      refuse(out, 400, "a visit is opened with the page's public key, 64 hex digits");
      return true;
    }
    std::string own;
    const Ticket t = take_ticket(ask.ticket, now_s, own);
    if (t == Ticket::over) {
      refuse(out, 401, "this page's ticket is over: load it again");
      return true;
    }
    if (visits_.size() >= kMostVisits)
      visits_.erase(std::min_element(
          visits_.begin(), visits_.end(),
          [](const auto& a, const auto& b) { return a.second.opened_s < b.second.opened_s; }));
    net::Key seed;
    net::os_random_bytes(seed.data(), seed.size());
    const net::Key secret = net::box_secret(seed), mine = net::box_public(secret);
    net::os_random_bytes(seed.data(), seed.size());
    const std::string number = net::key_to_hex(seed).substr(0, web::kVisitNumber);
    Visit& v = visits_[number];
    v.key = web::visit_key(secret, page, page, mine);
    v.opened_s = v.last_s = now_s;
    v.own = own;
    v.decoy = t == Ticket::none || !ask.same_origin;
    out.body = web::write_visit(number, mine);
    return true;
  }
  const std::string_view rest = path.substr(web::kUnlockPath.size());
  const size_t slash = rest.find('/');
  const auto visit = visits_.find(rest.substr(0, slash));
  if (slash == std::string_view::npos || visit == visits_.end()) {
    refuse(out, 401, "this visit is over: open another");
    return true;
  }
  Visit& v = visit->second;
  if (!ask.same_origin) v.decoy = true;
  const std::string_view of = rest.substr(slash + 1);
  const std::string_view sha = of.substr(0, 64), end = of.substr(std::min<size_t>(64, of.size()));
  std::vector<std::pair<web::LockId, net::Key>> keys;
  const auto add = [&](std::string_view hex) {
    web::LockId id;
    if (web::lock_id(hex, id)) keys.emplace_back(id, v.decoy ? decoy_of(id) : key_of(id));
  };
  add(sha);
  if (keys.empty() || (!end.empty() && end != ".files" && end != ".finer")) {
    refuse(out, 404, "keys are asked for by a pack's hash, or a list's name");
    return true;
  }
  if (!end.empty()) {
    std::vector<uint8_t> text;
    web::FileList list;
    std::string why;
    if (!read_file(fs::path(dir) / "content" / std::string(of), text) ||
        !web::read_file_list({reinterpret_cast<const char*>(text.data()), text.size()}, list,
                             why)) {
      refuse(out, 404, "no such file list");
      return true;
    }
    for (const web::ListedFile& f : list.files) add(f.sha);
  }
  std::error_code ec;
  const bool beside = end.empty() && beside_viewer(sha);
  if (end.empty() && !beside && !fs::exists(fs::path(dir) / content_path(sha), ec)) {
    refuse(out, 404, "a file's own key comes with its list's");
    return true;
  }
  if (!beside && !v.decoy) {
    bool hour = false;
    const int64_t wait = wait_for(v, std::string(sha), ask.from, now_s, hour);
    if (wait > 0) {
      out.code = 429;
      out.body = hour ? "You have opened " + std::to_string(maps_an_hour) +
                            " maps here in the last hour, the most this hub gives. Try again in " +
                            std::to_string((wait + 59) / 60) + " minutes.\n"
                      : std::string(web::kWaitWord) + std::to_string(wait) + "\n";
      return true;
    }
  }
  out.type = "application/octet-stream";
  out.body = web::seal_keys(keys, v.key, visit->first, Nonce().bytes);
  return true;
}

}  // namespace ge::hub
