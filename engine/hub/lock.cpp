// The hub's half of the lock, defined (lock.hpp).
//
// ge:summary The hub's lock defined: the key file, visits opened and forgotten, keys handed out
// ge:keywords hub lock visit unlock lock-key keys-of-a-list
// ge:skill net
// ge:test tests/hub_lock_test.cpp
#include "hub/lock.hpp"

#include <algorithm>
#include <filesystem>
#include <utility>
#include <vector>

#include "core/replace_file.hpp"
#include "hub/content.hpp"
#include "hub/content_files.hpp"
#include "net/token.hpp"
#include "web/file_list.hpp"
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

void Lock::lock(Answer& a) const {
  net::Key id;
  if (a.code != 200 || !web::lock_id(a.lock, id)) return;
  a.body = web::lock_file(a.body, id, key_of(id), Nonce().bytes);
}

bool Lock::answer(std::string_view path, const UnlockAsk& ask, const std::string& dir,
                  int64_t now_s, Answer& out) {
  if (path.rfind(web::kUnlockPath, 0) != 0) return false;
  out = {};
  out.type = "text/plain; charset=utf-8";
  out.own_page = true;
  if (!ask.same_origin) {
    refuse(out, 403, "the keys are for this hub's own pages, asked for by a browser");
    return true;
  }
  std::erase_if(visits_, [&](const auto& v) { return now_s - v.second.opened_s >= kVisitS; });
  if (path == web::visit_url()) {
    net::Key page;
    if (!web::lock_id(ask.visitor, page)) {
      refuse(out, 400, "a visit is opened with the page's public key, 64 hex digits");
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
    visits_[number] = {web::visit_key(secret, page, page, mine), now_s};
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
  const std::string_view of = rest.substr(slash + 1);
  const std::string_view sha = of.substr(0, 64), end = of.substr(std::min<size_t>(64, of.size()));
  std::vector<std::pair<web::LockId, net::Key>> keys;
  const auto add = [&](std::string_view hex) {
    web::LockId id;
    if (web::lock_id(hex, id)) keys.emplace_back(id, key_of(id));
  };
  add(sha);
  if (keys.empty() || (!end.empty() && end != ".files" && end != ".finer")) {
    refuse(out, 404, "keys are asked for by a file's hash, or a list's name");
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
  out.type = "application/octet-stream";
  out.body = web::seal_keys(keys, visit->second.key, visit->first, Nonce().bytes);
  return true;
}

}  // namespace ge::hub
