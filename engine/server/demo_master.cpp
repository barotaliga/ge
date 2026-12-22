// A server's recordings sent to a demo master, defined: the URL, the outbox, the signed POST and
// what each answer does.
//
// ge:summary The demo master's sender defined: the outbox, the signed POST, the answers, retries
// ge:keywords demo-master outbox upload retry backoff refused
// ge:skill net replay
// ge:test tests/server_demo_master_test.cpp
#include "server/demo_master.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <system_error>

#include "account/host.hpp"
#include "core/json_read.hpp"
#include "mod/sha256.hpp"
#include "net/demo_upload.hpp"

namespace ge::server {

namespace fs = std::filesystem;
namespace gn = ge::net;

namespace {

void wait_more(DemoMaster& m, double now_s, int64_t hub_wait_s) {
  if (hub_wait_s > 0) {
    m.next_try_s = now_s + static_cast<double>(std::min<int64_t>(hub_wait_s, 86400));
    return;
  }
  m.backoff_s = m.backoff_s <= 0 ? kRetryFirstS : std::min(m.backoff_s * 2, kRetryMostS);
  m.next_try_s = now_s + m.backoff_s;
}

// The hub's words for an answer: its JSON's `result`, else the status.
std::string hub_said(const gn::HttpFetch& f) {
  const std::string text(f.body.begin(), f.body.end());
  std::string result, why;
  ge::core::FlatJson j;
  if (ge::core::read_flat(text, j, why))
    if (const auto r = j.find("result");
        r != j.end() && r->second.kind == ge::core::JsonValue::Kind::string)
      result = r->second.text;
  return result.empty() ? gn::http_status_text(f.status) : result;
}

// The outbox kept under its cap, the oldest dropped.
void trim(DemoMaster& m, std::vector<std::string>& lines) {
  std::vector<fs::path> files = demo_master_waiting(m);
  int64_t total = 0;
  std::error_code ec;
  for (const fs::path& p : files) total += static_cast<int64_t>(fs::file_size(p, ec));
  for (const fs::path& p : files) {
    if (total <= kOutboxBytes) break;
    if (p == m.file && m.sending) continue;
    total -= static_cast<int64_t>(fs::file_size(p, ec));
    fs::remove(p, ec);
    lines.push_back("demo master: the outbox is full; dropped " + p.filename().string());
  }
}

}  // namespace

std::string demo_master_url(std::string_view setting) {
  while (!setting.empty() && setting.front() == ' ') setting.remove_prefix(1);
  while (!setting.empty() && (setting.back() == ' ' || setting.back() == '/'))
    setting.remove_suffix(1);
  if (setting.empty()) return {};
  std::string url(setting);
  if (url.find("://") == std::string::npos) url = "http://" + url;
  gn::HttpUrl u;
  if (!gn::read_http_url(url, u)) return {};
  if (u.path == "/" || u.path.empty()) url += std::string(gn::kUploadPath);
  return url;
}

void demo_master_set(DemoMaster& m, const std::string& setting, const fs::path& game_dir,
                     std::vector<std::string>& lines) {
  // The server asks every frame: a setting it could not use is told once, not each time.
  if (m.asked && setting == m.setting && game_dir == m.game_dir) return;
  m.asked = true;
  m.game_dir = game_dir;
  if (m.sending) gn::http_cancel(m.fetch);
  m.sending = false;
  m.on = false;
  m.setting = setting;
  if (setting.empty()) return;
  m.url = demo_master_url(setting);
  if (m.url.empty()) {
    lines.push_back("sv_demo_master " + setting +
                    " is not an address; set it to the hub's web address, such as "
                    "https://hub.example.org or 203.0.113.7:28080");
    return;
  }
  gn::Key seed{};
  bool made = false;
  std::string error;
  std::error_code made_dir;
  fs::create_directories(game_dir, made_dir);  // a fresh server's folder may not exist yet
  if (!account::load_or_make_key((game_dir / "server.key").string(), seed, made, error)) {
    lines.push_back("demo master: " + error + "; recordings are not sent");
    return;
  }
  m.keys = gn::sign_keys(seed);
  gn::wipe(seed.data(), seed.size());
  m.outbox = game_dir / "demo-outbox";
  std::error_code ec;
  fs::create_directories(m.outbox, ec);
  if (ec) {
    lines.push_back("demo master: cannot make " + m.outbox.string() + " (" + ec.message() +
                    "); recordings are not sent");
    return;
  }
  m.on = true;
  m.next_try_s = 0;
  m.backoff_s = 0;
  lines.push_back("demo master: finished recordings go to " + m.url +
                  "; give its operator this line: " + gn::key_to_hex(m.keys.pub) + " <name>");
}

bool demo_master_add(DemoMaster& m, const fs::path& recording, std::vector<std::string>& lines) {
  if (!m.on) return true;
  const std::optional<std::string> sha = mod::sha256_file(recording);
  if (!sha) {
    lines.push_back("demo master: cannot read " + recording.string() + "; it is not sent");
    return false;
  }
  const fs::path to = m.outbox / (*sha + ".ged");
  std::error_code ec;
  if (!fs::exists(to, ec)) fs::copy_file(recording, to, ec);
  if (ec) {
    lines.push_back("demo master: cannot copy " + recording.string() + " into the outbox (" +
                    ec.message() + "); it is not sent");
    return false;
  }
  trim(m, lines);
  m.next_try_s = 0;  // a new file goes now, whatever the last one waits for
  return true;
}

std::vector<fs::path> demo_master_waiting(const DemoMaster& m) {
  std::vector<std::pair<fs::file_time_type, fs::path>> found;
  std::error_code ec;
  for (fs::directory_iterator it(m.outbox, ec), end; !ec && it != end; it.increment(ec)) {
    if (!it->is_regular_file(ec) || it->path().extension() != ".ged") continue;
    found.emplace_back(it->last_write_time(ec), it->path());
  }
  std::sort(found.begin(), found.end());
  std::vector<fs::path> out;
  out.reserve(found.size());
  for (auto& f : found) out.push_back(std::move(f.second));
  return out;
}

void demo_master_update(DemoMaster& m, double now_s, int64_t unix_s,
                        std::vector<std::string>& lines) {
  if (!m.on) return;
  if (!m.sending) {
    if (now_s < m.next_try_s) return;
    const std::vector<fs::path> waiting = demo_master_waiting(m);
    if (waiting.empty()) {
      m.next_try_s = now_s + 5;  // a file another process left is seen within seconds
      return;
    }
    m.file = waiting.front();
    std::ifstream in(m.file, std::ios::binary);
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),
                               std::istreambuf_iterator<char>());
    if (!in.good() && !in.eof()) {
      wait_more(m, now_s, 0);
      return;
    }
    gn::UploadClaim c;
    c.server = m.keys.pub;
    c.unix_s = unix_s;
    c.size = static_cast<int64_t>(bytes.size());
    c.sha = mod::sha256_hex(bytes.data(), bytes.size());
    gn::HttpOptions o;
    o.method = "POST";
    o.headers = gn::upload_headers(c, m.keys);
    o.body = std::move(bytes);
    o.redirects = 0;
    o.expect_continue = true;  // a refusal from the head costs no body
    o.stall_s = 600;           // the hub answers only once the whole file is in
    o.most_bytes = 65536;
    gn::http_start(m.fetch, m.url, o, now_s);
    m.sending = true;
    return;
  }
  if (!gn::http_step(m.fetch, now_s)) return;
  m.sending = false;
  const std::string name = m.file.filename().string();
  std::error_code ec;
  if (m.fetch.state == gn::HttpState::failed) {
    wait_more(m, now_s, 0);
    lines.push_back("demo master: " + m.url + ": " + m.fetch.error + "; trying " + name +
                    " again in " + std::to_string(static_cast<int>(m.next_try_s - now_s)) + " s");
    return;
  }
  const int code = m.fetch.status;
  const std::string said = hub_said(m.fetch);
  if (code == 200 || code == 201) {
    fs::remove(m.file, ec);
    m.sent++;
    m.backoff_s = 0;
    m.next_try_s = now_s;
    lines.push_back("demo master: " + name + " " + said);
  } else if (code == 413 || code == 422) {
    fs::create_directories(m.outbox / "refused", ec);
    fs::rename(m.file, m.outbox / "refused" / m.file.filename(), ec);
    m.refused++;
    m.next_try_s = now_s;
    lines.push_back("demo master: the hub refused " + name + ": " + said +
                    "; it is kept in demo-outbox/refused and not sent again");
  } else {
    wait_more(m, now_s, m.fetch.retry_after_s);
    lines.push_back("demo master: " + name + ": " + said + "; trying again in " +
                    std::to_string(static_cast<int>(m.next_try_s - now_s)) + " s");
  }
}

int demo_master_take(DemoMaster& m, bool (*done)(void* game, std::string& path), void* game,
                     std::vector<std::string>& lines, int most) {
  if (done == nullptr || game == nullptr) return 0;
  int n = 0;
  std::string path;
  while (n < most && done(game, path)) {
    demo_master_add(m, path, lines);
    path.clear();
    n++;
  }
  return n;
}

}  // namespace ge::server
