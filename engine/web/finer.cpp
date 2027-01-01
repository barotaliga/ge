// The finer files' background fetch, defined (finer.hpp): the steps a poll takes, on any platform.
//
// ge:summary The finer files' fetch defined: list, files, checks, the pack, more asked for later
// ge:keywords web finer poll retry checked plain_file
// ge:skill net
// ge:test tests/web_finer_test.cpp
#include "web/finer.hpp"

#include <algorithm>
#include <span>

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

void Finer::let_go() {
  want_.clear();
  come_.clear();
  lack_.clear();
  paks_.clear();
  pak_files_.clear();
  pak_bytes_ = {};
}

void Finer::stop() {
  if (step_ != Step::idle) io_.drop();
  step_ = Step::idle;
  now_ = {};
  let_go();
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
  let_go();
  if (++failed_ <= kFinerTries) return again(kFinerAskS);
  step_ = Step::idle;
  now_.state = FinerState::failed;
}

void Finer::read_list(const std::string& text, int status, const FileStore& store) {
  ListWait wait;
  FileList list;
  std::string error;
  if (status == 204 || status == 404) {  // none for this pack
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
    asks.push_back({want_.size(), file_url(f.sha), f.sha});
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
  left_ = unseen_ = want_.size();
  step_ = Step::fetching;
  now_.state = FinerState::fetching;
  io_.ask_browser(asks);
}

// A file the browser was asked for: its copy checked, or the hub's to send.
void Finer::read_kept(FinerGot& got, FileStore& store) {
  const ListedFile& f = want_[got.index];
  const uint64_t size = got.bytes.size();
  unseen_--;
  if (got.status == 200 && got.checked && size == f.bytes) {
    come_[got.index] = std::move(got.bytes);
  } else if (got.status != 200 || !plain_file(f, std::move(got.bytes), come_[got.index])) {
    come_[got.index].clear();  // none there, or damaged
    lack_.push_back(got.index);
    return;
  }
  store.from_browser += size;
  now_.bytes += f.bytes;
  left_--;
}

// The next file of the pak in hand; false when it is not the one asked for.
bool Finer::read_sent(FileStore& store) {
  const size_t i = paks_[pak_].files[pak_at_];
  const ListedFile& f = want_[i];
  const std::span<const uint8_t> sent = pak_files_[pak_at_];
  std::vector<uint8_t> bytes(sent.begin(), sent.end());
  io_.open(bytes);
  if (!plain_file(f, std::move(bytes), come_[i])) return false;
  store.from_hub += sent.size();
  store.fetched++;
  io_.keep(file_url(f.sha), come_[i]);
  now_.bytes += f.bytes;
  left_--;
  if (++pak_at_ == pak_files_.size()) {
    pak_files_.clear();
    pak_bytes_ = {};
  }
  return true;
}

void Finer::ask_paks() {
  std::sort(lack_.begin(), lack_.end());  // as listed, however the browser answered
  paks_ = pak_asks(want_, lack_);
  lack_.clear();
  std::vector<std::string> urls;
  urls.reserve(paks_.size());
  for (const PakAsk& p : paks_) urls.push_back(p.url);
  io_.ask_paks(urls);
}

void Finer::read_files(FileStore& store) {
  for (uint64_t worked = 0; worked < kPollBytes && left_ > 0;) {
    if (!pak_files_.empty()) {
      worked +=
          std::max<uint64_t>(pak_files_[pak_at_].size(), want_[paks_[pak_].files[pak_at_]].bytes);
      if (!read_sent(store)) return fail();
      continue;
    }
    FinerGot got;
    if (!io_.come(got)) break;
    if (got.from_browser) {
      if (got.index >= want_.size()) continue;
      if (!got.checked) worked += got.bytes.size();
      read_kept(got, store);
      if (unseen_ == 0 && !lack_.empty()) ask_paks();
      continue;
    }
    std::string why;
    if (got.status != 200 || got.index >= paks_.size()) return fail();
    pak_ = got.index;
    pak_at_ = 0;
    pak_bytes_ = std::move(got.bytes);
    if (!split_pak(pak_bytes_, paks_[pak_].shas, pak_files_, why)) return fail();
  }
  if (left_ > 0) return;
  for (size_t i = 0; i < want_.size(); i++) {
    store.held.insert(want_[i].sha);
    ready_.emplace_back(std::move(want_[i].name), std::move(come_[i]));
  }
  let_go();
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
