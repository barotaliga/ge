// A page's game drawn with the hub's upscaled graphics (finer_look.hpp).
//
// ge:summary The finer pack laid out in the page's memory, and the cache's root pointed at it
// ge:keywords web viewer finer place_sent cache-root memory-files lay_out
// ge:skill net classicenhance
#include "shooters_edge/web/finer_look.hpp"

#include <cstdio>
#include <cstdlib>
#include <span>
#include <vector>

#include "shooters_edge/classic/enhance/sent.hpp"
#include "vfs/pak.hpp"
#include "web/browser.hpp"

namespace shooters_edge::web {

namespace {
constexpr const char* kFine = "/finer";       // the cache's root with what came
constexpr const char* kPlain = "/finer-off";  // one that is never there
}  // namespace

look::Picture page_look() {
  look::Picture p;
  p.ce.wall_texels = kPageWallTexels;
  p.ce.picture_side = kPagePictureSide;
  return p;
}

FinerLook::FinerLook(const ge::web::ViewerArgs& args, ge::web::FileStore& kept)
    : kept_(kept), fetch_(ge::web::page_finer_io()), pack_(kept.pack) {
  if (pack_.empty() && !args.packs.empty()) pack_ = ge::web::pack_sha_of(args.packs.front());
  point(args.finer);
}

void FinerLook::point(bool on) {
  on_ = on;
  setenv("GE_CLASSIC_CACHE", on ? kFine : kPlain, 1);
}

bool FinerLook::lay_out(const std::vector<uint8_t>& bytes) {
  ge::vfs::Pak pak;
  std::string why;
  if (!ge::vfs::read_pak(bytes, &pak, &why)) {
    std::fprintf(stderr, "shooters_edge_viewer: the finer files: %s\n", why.c_str());
    return false;
  }
  size_t n = 0, left = 0;
  for (const ge::vfs::PakEntry& e : pak.entries) {
    const std::span<const uint8_t> file = ge::vfs::pak_file(bytes, e);
    if (room_.takes(e.path, file))
      n += ge::classic::place_sent(kFine, file) ? 1 : 0;
    else
      ++left;
  }
  std::printf("shooters_edge_viewer: %zu upscaled pictures, %zu bytes\n", n, bytes.size());
  if (left > 0)
    std::printf("shooters_edge_viewer: %zu more left as they were: the page has no room\n", left);
  have_ = have_ || n > 0;
  return n > 0;
}

void FinerLook::first() {
  if (!on_ || pack_.empty()) return;
  std::vector<uint8_t> pak;
  if (fetch_.kept(pack_, kept_, pak)) lay_out(pak);
  fetch_.start(pack_);
}

void FinerLook::map(std::string_view pack_sha) {
  if (pack_sha.empty() || pack_sha == pack_) return;
  pack_ = pack_sha;
  room_ = {kPagePictureBytes, kPagePictureSide};
  if (on_) fetch_.start(pack_);
}

bool FinerLook::step(double now_s) {
  bool again = false;
  if (const bool wanted = ge::web::page_finer(); wanted != on_) {
    point(wanted);
    again = have_;
    owed_ = false;
    if (wanted)
      fetch_.start(pack_);
    else
      fetch_.stop();
  }
  if (!on_) return again;
  if (fetch_.poll(kept_).state == ge::web::FinerState::whole) {
    std::vector<uint8_t> pak;
    if (fetch_.take(pak) && lay_out(pak)) owed_ = true;
  }
  if (owed_ && now_s - last_s_ >= kAgainS) {
    owed_ = false;
    again = true;
  }
  if (again) last_s_ = now_s;
  return again;
}

}  // namespace shooters_edge::web
