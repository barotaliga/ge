// Tests a site of a game's own kind, which is asked for what the player looks for: nothing asked
// before he looks, each question once, the newest asked after the one going on, its rows in place
// of the last ones, headers sent to that address alone, and a fetch that outlives its row.
//
// ge:summary Tests sites asked a question: look_for, answers kept, own headers, known, set_sites
// ge:keywords test net-recordings asked-site look_for question headers redirect known-sites
// ge:skill replay net testing
#include <atomic>
#include <chrono>
#include <filesystem>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "net/tcp_socket.hpp"
#include "replay/net_recordings.hpp"
#include "temp_dir.hpp"

using namespace ge::replay;
namespace gn = ge::net;
namespace fs = std::filesystem;

namespace {

// A site that keeps each request's head, and can hold its answers back.
class Site {
 public:
  std::map<std::string, std::string> pages;  // filled before `open`: a whole answer each
  std::atomic<bool> holds = false;

  bool open() {
    std::string why;
    if (!gn::tcp_listen(listener_, gn::loopback_v4(0), &why)) {
      ge::test::skip("no loopback TCP socket here: " + why);
      return false;
    }
    hand_ = std::thread([this] {
      while (!over_) {
        gn::TcpStream s;
        if (gn::tcp_accept(listener_, s)) answer(s);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
      }
    });
    return true;
  }
  std::string url() const { return "http://127.0.0.1:" + std::to_string(listener_.local.port); }
  std::vector<std::string> heads() {
    const std::lock_guard hold(lock_);
    return heads_;
  }
  ~Site() {
    over_ = true;
    if (hand_.joinable()) hand_.join();
    gn::tcp_close_listener(listener_);
  }

 private:
  void answer(gn::TcpStream& s) {
    std::vector<uint8_t> in;
    std::string head;
    while (!over_ && !s.closed && head.find("\r\n\r\n") == std::string::npos) {
      gn::tcp_pump(s);
      gn::tcp_take_bytes(s, in);
      head.assign(in.begin(), in.end());
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    {
      const std::lock_guard hold(lock_);
      heads_.push_back(head);
    }
    while (holds && !over_) std::this_thread::sleep_for(std::chrono::milliseconds(1));
    const size_t from = head.find(' ') + 1;
    const auto p = pages.find(head.substr(from, head.find(' ', from) - from));
    const std::string out =
        p != pages.end() ? p->second : "HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n";
    gn::tcp_send_bytes(s, reinterpret_cast<const uint8_t*>(out.data()), out.size());
    gn::tcp_flush({&s});
    gn::tcp_close(s);
  }

  gn::TcpListener listener_;
  std::vector<std::string> heads_;
  std::mutex lock_;
  std::atomic<bool> over_ = false;
  std::thread hand_;
};

std::string ok(const std::string& body) {
  return "HTTP/1.1 200 OK\r\nConnection: close\r\nContent-Length: " + std::to_string(body.size()) +
         "\r\n\r\n" + body;
}

// A league's answer is a file's name a line.
AskedSiteKind league(const std::string& url) {
  return {.word = "league:",
          .find = [url](const SiteGet& get, const RecordingSite& site, std::string_view words,
                        SiteListing& out, std::string& why) {
            std::string body, page(words);
            for (char& c : page)
              if (c == ' ') c = '-';
            if (!get(url + "/" + site.item + "/" + page, {{"X-Key", "hush"}}, body, why))
              return false;
            for (size_t at = 0; at < body.size();) {
              const size_t end = body.find('\n', at);
              SiteRecording one;
              one.facts.name = body.substr(at, end - at);
              one.url = url + "/files/" + one.facts.name;
              out.recordings.push_back(std::move(one));
              at = end + 1;
            }
            return true;
          }};
}

struct Desk {
  fs::path folder;
  ge::console::Console con;
  NetRecordings net;
  std::vector<std::string> said;
  Desk(const std::string& name, const Site& site) : folder(fs::temp_directory_path() / name) {
    ge::test::clear_dir(folder);
    net.add_settings(con.cvars());
    NetRecordingsSetup s;
    s.folder = (folder / "demos").string();
    s.cache = (folder / "lists").string();
    s.reading.endings = {".rec"};
    s.reading.own = {league(site.url())};
    s.reading.known = {{"league:north", "The northern league"}, {"league:south", "The southern"}};
    s.say = [this](const std::string& line) { said.push_back(line); };
    net.set(std::move(s));
  }
  ~Desk() { ge::test::clear_dir(folder); }
  template <class T>
  bool until(const T& is) {
    for (int i = 0; i < 5000; i++) {
      net.step();
      if (is()) return true;
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return false;
  }
  std::string names() {
    if (!until([&] { return net.settled(); })) return "it never settled";
    std::string out;
    for (const RecordingRef& r : net.rows()->list) out += (out.empty() ? "" : " ") + r->facts.name;
    return out;
  }
};

}  // namespace

TEST(a_site_is_asked_for_what_the_player_looks_for) {
  Site site;
  site.pages = {{"/north/9-vs-dr", ok("9vsdr.rec\n../up.rec\nnotes.txt\n")},
                {"/north/one", ok("one.rec\n")},
                {"/north/two", ok("")},
                {"/files/one.rec", ok("the first")}};
  if (!site.open()) return;
  Desk d("ge_net_asked", site);
  d.net.set_sites({"league:north"});
  d.net.open(0);
  d.net.look_for("  ");
  CHECK(d.names().empty() && site.heads().empty());
  CHECK(d.con.cvars().find("demo_sources")->value.empty());

  d.net.look_for(" 9 vs dr ");
  CHECK(d.net.asking());
  // Names are the site's: made into ones that stay in their folder.
  const std::string got = d.names();
  CHECK_MSG(got == "9vsdr.rec _up.rec", got);
  CHECK(d.net.sites()[0].state == NetSite::State::listed && d.net.sites()[0].count == 2);

  // While it is asked, only the last words wait their turn.
  site.holds = true;
  d.net.look_for("one");
  CHECK(d.until([&] { return site.heads().size() == 2; }));
  for (const char* words : {"tw", "two", "one", "two"}) d.net.look_for(words);
  site.holds = false;
  CHECK(d.names().empty());
  CHECK(site.heads().size() == 3);
  // Asked before: its rows again, and nothing is sent.
  d.net.look_for("one");
  CHECK(d.names() == "one.rec");
  CHECK(site.heads().size() == 3);

  // A fetch waits for its turn with what it needs, though the list has gone on.
  const std::string path = d.net.rows()->list[0]->facts.path;
  d.net.fetch(path);
  d.net.look_for("two");
  CHECK(d.until([&] { return d.net.coming() == 0; }));
  CHECK_MSG(!d.net.file_of(path).empty(), d.net.fetching(path).why);

  d.net.ask_again();
  d.names();
  CHECK(site.heads().size() == 5);
}

TEST(no_answer_leaves_what_was_there_and_is_not_asked_again_at_once) {
  Site site;
  site.pages = {
      {"/north/one", ok("one.rec\n")},
      {"/north/gone", "HTTP/1.1 302 Found\r\nLocation: /north/one\r\nContent-Length: 0\r\n\r\n"}};
  if (!site.open()) return;
  Desk d("ge_net_asked_bad", site);
  d.net.set_sites({"league:north"});
  d.net.look_for("one");
  CHECK(d.names() == "one.rec");
  // Pointed on to another address, the headers do not follow, so nobody does.
  d.net.look_for("gone");
  CHECK(d.names() == "one.rec");
  CHECK(d.net.sites()[0].state == NetSite::State::failed);
  d.net.look_for("gone");
  CHECK(d.names() == "one.rec");
  const std::vector<std::string> heads = site.heads();
  CHECK(heads.size() == 2);
  for (const std::string& h : heads) CHECK(h.find("X-Key: hush\r\n") != std::string::npos);
  CHECK(d.said.size() == 1);
  for (const std::string& line : d.said) CHECK_MSG(line.find("hush") == std::string::npos, line);
}

TEST(known_sites_are_offered_till_they_are_in_the_list) {
  Site site;
  if (!site.open()) return;
  Desk d("ge_net_known", site);
  d.net.open(0);
  CHECK(d.net.known().size() == 2);
  std::string why;
  CHECK_MSG(d.net.change_site(0, "league:north", why), why);
  CHECK(d.con.cvars().find("demo_sources")->value == "league:north");
  CHECK(d.net.known().size() == 1 && d.net.known()[0].words == "league:south");
  CHECK(!d.net.change_site(1, "league:north", why));
  CHECK(d.names().empty() && site.heads().empty());
  // A word the game lacks is no site of anyone's.
  RecordingSite none;
  CHECK(!read_site("league:north", none, why));
}
