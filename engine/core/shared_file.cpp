// A file's bytes held once (shared_file.hpp): the table of files held, the mapping, the read.
//
// ge:summary share_file defined: the files held now by their identity, mapped or read whole
// ge:keywords shared-file share_file mmap memory-map identity weak-table
// ge:skill write-code
// ge:test tests/core_shared_file_test.cpp
#include "core/shared_file.hpp"

#include <mutex>
#include <string>
#include <system_error>

#include "core/read_file.hpp"

#if (defined(__unix__) || defined(__APPLE__)) && !defined(__EMSCRIPTEN__)
#define GE_MAPS_FILES 1
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#else
#define GE_MAPS_FILES 0
#endif

namespace ge::core {

namespace {

namespace fs = std::filesystem;

// What tells a file from every other, and from itself once it is written again.
struct Identity {
  std::string name;  // where the system numbers its files, empty
  uint64_t device = 0, number = 0;
  uint64_t size = 0;
  int64_t written = 0;  // when it was last written, in the system's finest unit
  bool operator==(const Identity&) const = default;
};

// One file somebody holds, or is reading now. Its own lock lets two files be read side by side and
// makes a second asker of one file wait for the first's bytes.
struct Held {
  Identity id;
  std::mutex reading;
  std::weak_ptr<const FileBytes> bytes;
};

struct Table {
  std::mutex lock;
  std::vector<std::shared_ptr<Held>> files;
};

Table& table() {
  static Table* t = new Table;  // never destroyed: a holder may outlive every static
  return *t;
}

// The table's row for `id`, made when there is none; rows nobody holds or reads are dropped.
std::shared_ptr<Held> row_of(const Identity& id) {
  Table& t = table();
  const std::scoped_lock lock(t.lock);
  std::erase_if(t.files, [](const std::shared_ptr<Held>& h) {
    return h.use_count() == 1 && h->bytes.expired();
  });
  for (const std::shared_ptr<Held>& h : t.files)
    if (h->id == id) return h;
  auto h = std::make_shared<Held>();
  h->id = id;
  t.files.push_back(h);
  return h;
}

// The bytes held under `id`, or `load`ed and held from now on.
template <class Load>
bool share(const Identity& id, FileBytes& out, Load load) {
  const std::shared_ptr<Held> row = row_of(id);
  const std::scoped_lock lock(row->reading);
  std::shared_ptr<const FileBytes> bytes = row->bytes.lock();
  if (bytes == nullptr) {
    FileBytes fresh;
    if (!load(fresh)) return false;
    bytes = std::make_shared<const FileBytes>(std::move(fresh));
    row->bytes = bytes;
  }
  const std::span<const uint8_t> all(*bytes);
  out = FileBytes(std::move(bytes), all);
  return true;
}

bool read_whole(const fs::path& path, FileBytes& out) {
  std::vector<uint8_t> own;
  if (!read_file(path, own)) return false;
  out = FileBytes(std::move(own));
  return true;
}

#if GE_MAPS_FILES

struct Descriptor {
  int fd;
  explicit Descriptor(int f) : fd(f) {}
  Descriptor(const Descriptor&) = delete;
  Descriptor& operator=(const Descriptor&) = delete;
  ~Descriptor() {
    if (fd >= 0) ::close(fd);
  }
};

bool map_whole(int fd, size_t size, FileBytes& out) {
  void* at = ::mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0);
  if (at == MAP_FAILED) return false;
  std::shared_ptr<const void> keep(at, [size](void* p) { ::munmap(p, size); });
  out = FileBytes(std::move(keep), {static_cast<const uint8_t*>(at), size});
  return true;
}

#endif

}  // namespace

FileBytes::FileBytes(std::vector<uint8_t> own) {
  auto held = std::make_shared<const std::vector<uint8_t>>(std::move(own));
  bytes_ = *held;
  keep_ = std::move(held);
}

bool share_file(const fs::path& path, FileBytes& out) {
  out = {};
#if GE_MAPS_FILES
  const Descriptor file(::open(path.c_str(), O_RDONLY | O_CLOEXEC));
  struct stat s = {};
  if (file.fd < 0 || ::fstat(file.fd, &s) != 0) return false;
  // Nothing to map in an empty file, and a pipe or a made-up file has no size to map by.
  if (!S_ISREG(s.st_mode) || s.st_size <= 0) return read_whole(path, out);
#if defined(__APPLE__)
  const struct timespec when = s.st_mtimespec;
#else
  const struct timespec when = s.st_mtim;
#endif
  const Identity id{.name = {},
                    .device = static_cast<uint64_t>(s.st_dev),
                    .number = static_cast<uint64_t>(s.st_ino),
                    .size = static_cast<uint64_t>(s.st_size),
                    .written = static_cast<int64_t>(when.tv_sec) * 1'000'000'000 +
                               static_cast<int64_t>(when.tv_nsec)};
  return share(id, out, [&](FileBytes& fresh) {
    return map_whole(file.fd, static_cast<size_t>(s.st_size), fresh) || read_whole(path, fresh);
  });
#else
  std::error_code ec;
  const fs::path full = fs::weakly_canonical(path, ec);
  if (ec || !fs::is_regular_file(full, ec)) return read_whole(path, out);
  const std::uintmax_t size = fs::file_size(full, ec);
  if (ec) return read_whole(path, out);
  const auto when = fs::last_write_time(full, ec);
  if (ec) return read_whole(path, out);
  const std::u8string name = full.generic_u8string();
  const Identity id{.name = std::string(name.begin(), name.end()),
                    .device = 0,
                    .number = 0,
                    .size = static_cast<uint64_t>(size),
                    .written = static_cast<int64_t>(when.time_since_epoch().count())};
  return share(id, out, [&](FileBytes& fresh) { return read_whole(path, fresh); });
#endif
}

}  // namespace ge::core
