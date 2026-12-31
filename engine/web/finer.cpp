// The finer files' background fetch, defined (finer.hpp): the steps a poll takes, on any platform.
//
// ge:summary The finer files' fetch defined: list, files, checks, the pack, more asked for later
// ge:keywords web finer poll retry checked plain_file
// ge:skill net
// ge:test tests/web_finer_test.cpp
#include "web/finer.hpp"

#include <algorithm>

#include "mod/sha256.hpp"
#include "vfs/unpack.hpp"
#include "vfs/write_archive.hpp"

namespace ge::web {

bool is(const ListedFile& f, const std::vector<uint8_t>& bytes) {
  return bytes.size() == f.bytes && mod::sha256_hex(bytes.data(), bytes.size()) == f.sha;
}

bool plain_file(const ListedFile& f, std::vector<uint8_t> came, std::vector<uint8_t>& out) {
  if (is(f, came)) {  // as it is first: a file may be an archive of its own
    out = std::move(came);
    return true;
  }
  std::string why;
  return vfs::unpack_layer(came, out, why, kMostListedBytes) && is(f, out);
}

bool Finer::kept(std::string_view pack_sha, FileStore& store, std::vector<uint8_t>& pak) {
  if (pack_sha.empty()) return false;
  std::string text, error;
  FileList list;
  if (!io_.read_list(finer_url(pack_sha), text) || !read_file_list(text, list, error)) return false;
  std::vector<std::string> urls;
  std::vector<const ListedFile*> want;
  for (const ListedFile& f : list.files) {
    if (store.held.count(f.sha) != 0) continue;
    want.push_back(&f);
    urls.push_back(file_url(f.sha));
  }
  std::vector<std::vector<uint8_t>> bytes;
  if (want.empty() || !io_.all_kept(urls, bytes) || bytes.size() != want.size()) return false;
  std::vector<std::pair<std::string, std::vector<uint8_t>>> named;
  for (size_t i = 0; i < want.size(); i++) {
    if (!is(*want[i], bytes[i])) return false;  // the background fetch gets a sound one
    named.emplace_back(want[i]->name, std::move(bytes[i]));
  }
  if (!vfs::write_archive(named, &pak, &error)) return false;
  for (const ListedFile* f : want) {
    store.held.insert(f->sha);
    store.from_browser += f->bytes;
  }
  return true;
}

void Finer::stop() {
  if (step_ != Step::idle) io_.drop();
  step_ = Step::idle;
  now_ = {};
  want_.clear();
  come_.clear();
  ready_.clear();
}

void Finer::start(std::string_view pack_sha) {
  stop();
  if (pack_sha.empty()) return;
  url_ = finer_url(pack_sha);
  failed_ = 0;
  more_ = true;
  now_.state = FinerState::waiting;
  again(0);
}

void Finer::again(double in_s) {
  step_ = Step::resting;
  at_s_ = io_.now_s() + in_s;
}

void Finer::fail() {
  io_.drop();
  want_.clear();
  come_.clear();
  if (++failed_ <= kFinerTries) return again(kFinerAskS);
  step_ = Step::idle;
  now_.state = FinerState::failed;
}

void Finer::read_list(const std::string& text, int status, const FileStore& store) {
  ListWait wait;
  FileList list;
  std::string error;
  if (status == 404) {  // none for this pack
    step_ = Step::idle;
    now_.state = FinerState::none;
    return;
  }
  if (status == 202 && read_list_wait(text, wait)) return again(kFinerAskS);
  if (status != 200 || !read_file_list(text, list, error)) return fail();
  more_ = list.more;
  want_.clear();
  std::vector<FinerAsk> asks;
  now_.bytes = now_.total = 0;
  for (ListedFile& f : list.files) {
    if (store.held.count(f.sha) != 0) continue;
    asks.push_back({want_.size(), file_url(f.sha), f.sha, false});
    now_.total += f.bytes;
    want_.push_back(std::move(f));
  }
  if (want_.empty()) {
    failed_ = 0;
    if (!list.files.empty() || !more_) now_.state = FinerState::whole;
    if (more_) return again(kFinerAskS);
    step_ = Step::idle;
    return;
  }
  come_.assign(want_.size(), {});
  left_ = want_.size();
  step_ = Step::fetching;
  now_.state = FinerState::fetching;
  io_.ask_files(asks);
}

void Finer::read_files(FileStore& store) {
  FinerGot got;
  for (uint64_t worked = 0; worked < kPollBytes && left_ > 0 && io_.file_come(got); got = {}) {
    const size_t i = got.index;
    if (i >= want_.size()) continue;
    const ListedFile& f = want_[i];
    if (got.status != 200) return fail();
    const uint64_t sent = got.bytes.size();
    if (!got.checked) worked += std::max(sent, f.bytes);
    if (got.checked && got.bytes.size() == f.bytes) {
      come_[i] = std::move(got.bytes);
    } else if (!plain_file(f, std::move(got.bytes), come_[i])) {
      if (!got.from_browser) return fail();
      // The browser's copy is not the file: the hub's instead, in its place in the store.
      come_[i].clear();
      io_.ask_files({{i, file_url(f.sha), f.sha, true}});
      continue;
    }
    if (got.from_browser) {
      store.from_browser += sent;
    } else {
      store.from_hub += sent;
      store.fetched++;
      io_.keep(file_url(f.sha), come_[i]);
    }
    now_.bytes += f.bytes;
    left_--;
  }
  if (left_ > 0) return;
  for (size_t i = 0; i < want_.size(); i++) {
    store.held.insert(want_[i].sha);
    ready_.emplace_back(std::move(want_[i].name), std::move(come_[i]));
  }
  want_.clear();
  come_.clear();
  failed_ = 0;
  now_.state = FinerState::whole;
  if (more_) return again(kFinerAskS);
  step_ = Step::idle;
}

FinerNow Finer::poll(FileStore& store) {
  if (step_ == Step::resting && io_.now_s() >= at_s_) {
    step_ = Step::listing;
    io_.ask_list(url_);
  } else if (step_ == Step::listing) {
    std::string text;
    if (const int status = io_.list_come(text); status != 0) read_list(text, status, store);
  } else if (step_ == Step::fetching) {
    read_files(store);
  }
  return now_;
}

bool Finer::take(std::vector<uint8_t>& pak) {
  if (now_.state != FinerState::whole || ready_.empty()) return false;
  // A name listed again with other bytes since: the newest.
  std::vector<std::pair<std::string, std::vector<uint8_t>>> files;
  for (auto& [name, bytes] : ready_) {
    const auto had = std::find_if(files.begin(), files.end(),
                                  [&n = name](const auto& f) { return f.first == n; });
    if (had != files.end())
      had->second = std::move(bytes);
    else
      files.emplace_back(std::move(name), std::move(bytes));
  }
  ready_.clear();
  std::string error;
  return vfs::write_archive(files, &pak, &error);
}

}  // namespace ge::web
