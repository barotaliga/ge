// engine/web/finer.hpp: the finer files' fetch, against a hub and a browser's store made here. A
// pass gives one pack, only of files not given before; more is asked for later; a damaged file is
// never given; a second visit has them before the first frame.
//
// ge:summary Test: the finer files' background fetch: waits, passes, retries, damage, second visit
// ge:keywords test web finer background fetch retry damaged second-visit more
// ge:skill net testing
#include "web/finer.hpp"

#include <algorithm>
#include <deque>
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "mod/sha256.hpp"
#include "vfs/pak.hpp"
#include "vfs/zstd.hpp"

namespace gw = ge::web;

namespace {

using Bytes = std::vector<uint8_t>;
Bytes of(const std::string& s) { return {s.begin(), s.end()}; }
std::string sha(const Bytes& b) { return ge::mod::sha256_hex(b.data(), b.size()); }
const std::string kPack(64, 'a');

// The hub and the browser as the fetch sees them: every ask answered at the next poll.
struct Page {
  int status = 200;
  gw::FileList list;
  std::map<std::string, Bytes> hub, browser;  // by url
  std::deque<gw::FinerGot> come;
  int lists = 0, fetched = 0, paks = 0;
  double now = 0;

  void add(const std::string& name, const Bytes& b, bool packed = false) {
    list.files.push_back({sha(b), b.size(), name});
    hub[gw::file_url(sha(b))] = packed ? ge::vfs::zstd_pack(b) : b;
  }
  int answer(std::string& text) const {
    text = status == 202 ? gw::write_list_wait({}) : gw::write_file_list(list);
    return status;
  }
  gw::FinerIo io() {
    gw::FinerIo io;
    io.ask_list = [this](const std::string& url) {
      CHECK(url == gw::finer_url(kPack));
      lists++;
    };
    io.list_come = [this](std::string& text) { return answer(text); };
    io.ask_browser = [this](const std::vector<gw::FinerAsk>& a) {
      for (const gw::FinerAsk& f : a) {
        gw::FinerGot out;
        out.index = f.index;
        out.from_browser = true;
        out.status = browser.count(f.url) != 0 ? 200 : 404;
        if (out.status == 200) out.bytes = browser.at(f.url);
        out.checked = sha(out.bytes) == f.sha;
        come.push_back(out);
      }
    };
    io.ask_paks = [this](const std::vector<std::string>& urls) {
      for (size_t i = 0; i < urls.size(); i++) {
        gw::FinerGot out;
        out.index = i;
        std::vector<std::string> shas;
        CHECK(gw::pak_hashes(urls[i].substr(urls[i].find('=') + 1), shas));
        std::vector<std::pair<std::string, Bytes>> files;
        files.reserve(shas.size());
        for (const std::string& s : shas)
          files.emplace_back(gw::pak_name(s), hub.at(gw::file_url(s)));
        std::string error;
        CHECK(ge::vfs::write_pak(files, &out.bytes, &error));
        come.push_back(out);
        fetched += static_cast<int>(shas.size());
        paks++;
      }
    };
    io.open = [](Bytes&) {};
    io.come = [this](gw::FinerGot& out) {
      if (come.empty()) return false;
      out = come.front();
      come.pop_front();
      return true;
    };
    io.keep = [this](const std::string& url, const Bytes& b) { browser[url] = b; };
    io.drop = [this] { come.clear(); };
    io.read_list = [this](const std::string&, std::string& text) { return answer(text) == 200; };
    io.all_kept = [this](const std::vector<std::string>& urls, std::vector<Bytes>& out) {
      for (const std::string& u : urls) {
        if (browser.count(u) == 0) return false;
        out.push_back(browser.at(u));
      }
      return true;
    };
    io.now_s = [this] { return now; };
    return io;
  }
};

gw::FinerNow run(gw::Finer& f, gw::FileStore& store, int polls = 20) {
  gw::FinerNow now;
  for (int i = 0; i < polls; i++) now = f.poll(store);
  return now;
}

std::vector<std::string> names(const Bytes& pak) {
  ge::vfs::Pak dir;
  std::string error;
  CHECK(ge::vfs::read_pak(pak, &dir, &error));
  std::vector<std::string> out;
  out.reserve(dir.entries.size());
  for (const auto& e : dir.entries) out.push_back(e.path);
  return out;
}

}  // namespace

TEST(a_pass_gives_one_pack_and_later_ones_only_what_is_new) {
  Page p;
  p.status = 202;
  gw::Finer f(p.io());
  gw::FileStore store;
  Bytes pak;
  CHECK(f.poll(store).state == gw::FinerState::none);
  f.start(kPack);
  CHECK(run(f, store).state == gw::FinerState::waiting && p.lists == 1);
  p.status = 200;
  p.add("a.png", of("first"));
  p.add("b.tga", Bytes(5000, 7), true);
  p.list.more = true;
  p.now += gw::kFinerAskS;
  gw::FinerNow now = run(f, store);
  CHECK(now.state == gw::FinerState::whole && now.bytes == 5005 && now.total == 5005);
  CHECK(p.lists == 2 && f.take(pak) && names(pak) == std::vector<std::string>({"a.png", "b.tga"}));
  CHECK(!f.take(pak));
  p.add("c.png", of("third"));
  p.list.more = false;
  p.now += gw::kFinerAskS;
  CHECK(run(f, store).state == gw::FinerState::whole && f.take(pak));
  CHECK(names(pak) == std::vector<std::string>({"c.png"}) && p.fetched == 3 && p.lists == 3);
  p.now += 1000;
  run(f, store);
  CHECK(p.lists == 3);  // the list was whole: never asked again
}

TEST(a_second_visit_starts_with_them_only_when_all_are_there) {
  Page p;
  p.add("a.png", of("first"));
  p.add("b.png", of("second"));
  gw::Finer f(p.io());
  gw::FileStore store;
  Bytes pak;
  CHECK(!f.kept(kPack, store, pak) && !f.kept("", store, pak));
  f.start(kPack);
  CHECK(run(f, store).state == gw::FinerState::whole && f.take(pak));

  gw::Finer again(p.io());
  gw::FileStore fresh;
  CHECK(again.kept(kPack, fresh, pak) && names(pak).size() == 2 && fresh.from_hub == 0);
  again.start(kPack);
  CHECK(run(again, fresh).state == gw::FinerState::whole && !again.take(pak) && p.fetched == 2);

  p.add("c.png", of("third"));
  gw::FileStore third;
  CHECK(!f.kept(kPack, third, pak) && third.held.empty());
}

// What a browser lacks is a few asks, never one a file, and only of what it lacks.
TEST(hundreds_of_files_come_in_a_few_paks) {
  Page p;
  for (int i = 0; i < 380; i++)
    p.add(std::to_string(i) + ".png", of("picture " + std::to_string(i)));
  for (int i = 0; i < 130; i++) {
    const gw::ListedFile& l = p.list.files[static_cast<size_t>(i) * 2];
    p.browser[gw::file_url(l.sha)] = p.hub.at(gw::file_url(l.sha));
  }
  gw::Finer f(p.io());
  gw::FileStore store;
  Bytes pak;
  f.start(kPack);
  const gw::FinerNow now = run(f, store);
  CHECK(now.state == gw::FinerState::whole && now.bytes == now.total && f.take(pak));
  CHECK(names(pak).size() == 380 && p.fetched == 250 && p.paks == 5 && p.browser.size() == 380);
}

TEST(a_damaged_file_is_never_given) {
  Page p;
  p.add("a.png", of("first"));
  const std::string url = p.hub.begin()->first;
  p.browser[url] = of("f1rst");
  gw::Finer f(p.io());
  gw::FileStore store;
  Bytes pak;
  CHECK(!f.kept(kPack, store, pak));
  f.start(kPack);
  CHECK(run(f, store).state == gw::FinerState::whole && f.take(pak));  // the hub's in its place
  CHECK(p.browser[url] == of("first") && store.from_hub == 5);

  // The hub's own damaged: tried again a few times, then given up; the game goes on without.
  Page bad;
  bad.add("a.png", of("first"));
  bad.hub.begin()->second = of("f1rst");
  gw::Finer g(bad.io());
  gw::FileStore none;
  g.start(kPack);
  gw::FinerNow now;
  for (int i = 0; i < gw::kFinerTries + 3; i++, bad.now += gw::kFinerAskS) now = run(g, none);
  CHECK(now.state == gw::FinerState::failed && bad.lists == gw::kFinerTries + 1);
  CHECK(!g.take(pak) && none.held.empty() && bad.browser.empty());
}

TEST(a_pack_with_none_and_a_map_change) {
  Page p;
  p.status = 204;
  gw::Finer f(p.io());
  gw::FileStore store;
  f.start(kPack);
  CHECK(run(f, store).state == gw::FinerState::none && p.lists == 1);
  p.status = 200;
  p.add("a.png", of("first"));
  p.add("b.png", of("second"));
  f.start(kPack);
  f.poll(store), f.poll(store);
  f.start(kPack);  // the next map before the last one's came
  Bytes pak;
  CHECK(run(f, store).state == gw::FinerState::whole && f.take(pak) && names(pak).size() == 2);
}

TEST(a_file_that_is_an_archive_itself_is_given_as_it_is) {
  const Bytes inner = ge::vfs::zstd_pack(of("inside"));
  Bytes out;
  const gw::ListedFile f{sha(inner), inner.size(), "x.zst"};
  CHECK(gw::plain_file(f, inner, out) && out == inner);
  CHECK(gw::plain_file(f, ge::vfs::zstd_pack(inner), out) && out == inner);
  CHECK(!gw::plain_file(f, of("other"), out));
}
