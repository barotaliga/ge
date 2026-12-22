// A PICTURE OF THE ENHANCED CACHE READ STRAIGHT OFF THE DISK. The cache's stages write their
// pictures as `lab::encode_png` does: RGBA8, no row filter, the bytes stored and not packed. A map
// wants some hundreds of megabytes of them at once, and the general reader's work on such a file
// is two checksums and three copies of what lies there ready. This one hands the rows out as they
// are read, a small buffer at a time, so a caller that wants one channel of a picture never holds
// the rest.
//
//   StoredPng png;
//   if (!png.open(path)) ...               // not one of these: read it with lab::read_png
//   for (int y = 0; y < png.height; ++y)
//     if (!png.row(rgba)) ...              // width * 4 bytes
//
// What it checks: the header's checksum, the file's size to the byte (a write cut short), each
// stored block's length against its complement and each row's filter. The picture's own checksums
// it leaves: the cache is this machine's, each file renamed into place whole.
//
// ge:summary Reads the enhanced cache's own uncompressed PNGs row by row, without checksums
// ge:keywords classicenhance cache png stored-png stored-png rows uncompressed stored-deflate
// ge:keywords fast-read load streaming
// ge:skill classic classicenhance
// ge:test tests/classic_enhance_stored_png_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <vector>

namespace ge::classic {

class StoredPng {
 public:
  int width = 0, height = 0;

  // The file at `path` ready at its first row; false when it is missing, not one of these, or cut.
  bool open(const std::filesystem::path& path);
  // The next row's width * 4 bytes into `rgba`; false past the last row or where the file is
  // damaged.
  bool row(uint8_t* rgba);

 private:
  bool take(uint8_t* to, size_t n);  // the file's next bytes
  bool data(uint8_t* to, size_t n);  // the picture's, across its stored blocks

  std::ifstream file_;
  std::vector<uint8_t> held_;  // read ahead
  size_t at_ = 0, end_ = 0;    // what of it is left
  size_t block_ = 0;           // left of the stored block
  bool last_ = false;          // the block is the last one
};

}  // namespace ge::classic
