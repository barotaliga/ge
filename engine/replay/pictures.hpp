// SMALL PICTURES INSIDE A `.ged`: what a match looked like, kept with its recording, so a list or a
// site shows it with nothing drawn anew. By custom one of the closing scores (`result`) and up to
// three of its best moments (`moment`) a match; the format fixes neither the number nor the size.
//
// PICTURES ARE DRAWN FROM THE FINISHED RECORDING, never taken off a screen while somebody plays: a
// recorder that grabbed the player's own view would show what they alone could see, and cost them
// frames. A program that adds pictures opens the closed file and films it (docs/ged/README.md).
//
// WHERE. The closing word `pictures`, before `metadata`, so the description stays the last word.
// Old readers pass over a word they do not know. The value, in the file's own numbers
// (docs/ged/README.md): a format number, a count, then each picture's length and its fields: the ms
// since the start, the match (0 none, else its place in the description's list + 1), what it is of,
// a short text, width, height, the encoding's name, the encoded bytes. A field added later goes
// last: its length lets today's reader pass over it.
//
// A FILE MAY COME FROM A STRANGER. The limits below hold for what is written and what is read; a
// picture past one, or of an encoding or a kind not known, is passed over, and `picture_pixels`
// compares the size said with the encoded one before it asks for memory.
//
//   std::vector<Picture> all{make_picture(image, 610'000, 0, kPictureResult, "")};
//   put_pictures(file, all, error);
//   for (const Picture& p : pictures_of_file(path)) ...
//
// ge:summary Small pictures kept inside a .ged: written, read off its end, made from a drawn frame
// ge:keywords pictures thumbnail screenshot result-picture moment-picture embed ged closing-word
// ge:keywords jpeg
// ge:keywords put_pictures pictures_of_file pictures_of picture_pixels make_picture small_picture
// ge:keywords cut_pictures limits untrusted downscale
// ge:skill replay
// ge:test tests/replay_pictures_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "lab/raster.hpp"
#include "replay/stream.hpp"

namespace ge::replay {

// The final meta's word whose value is the recording's pictures.
inline constexpr std::string_view kPicturesWord = "pictures";

inline constexpr std::string_view kPictureResult = "result";  // the closing scores
inline constexpr std::string_view kPictureMoment = "moment";  // one of the match's best moments
inline constexpr std::string_view kPictureJpeg = "jpeg";      // baseline, as every decoder reads

// What is kept and what is believed at the most.
inline constexpr size_t kMostPictures = 64;
inline constexpr int kMostPictureSide = 2048;
inline constexpr int64_t kMostPicturePixels = int64_t{1920} * 1200;
inline constexpr size_t kMostPictureBytes = size_t{512} << 10;  // one, encoded
inline constexpr size_t kMostPicturesBytes = size_t{8} << 20;   // all of a file's
inline constexpr size_t kMostPictureText = 200;                 // bytes of UTF-8

struct Picture {
  int64_t time_ms = 0;  // since the recording's start
  int match = -1;       // its match's place in the description's list, from 0; -1: none
  std::string kind{kPictureMoment};
  std::string text;  // for people: "razor: five in ten seconds"
  int width = 0, height = 0;
  std::string encoding{kPictureJpeg};
  std::vector<uint8_t> bytes;
};

// The size a picture is made at unless a game asks another: a wide screen's. A screen of another
// shape keeps its shape at about as many pixels (4:3 becomes 416x312).
inline constexpr int kPictureWidth = 480, kPictureHeight = 270;

// `drawn` made small: the whole of it, in its own shape, at about width x height pixels (never
// larger than it was); each pixel the mean of the light it covers.
lab::Picture small_picture(const lab::Picture& drawn, int width = kPictureWidth,
                           int height = kPictureHeight);
// A picture for a file: `drawn` made small and encoded.
Picture make_picture(const lab::Picture& drawn, int64_t time_ms, int match, std::string_view kind,
                     std::string_view text);

// The word's value, and back. Read: what breaks a limit or is not known is left out; false with
// `why` when the value is of a later format or damaged (`out` is then what was read before that).
std::string pack_pictures(std::span<const Picture> pictures);
bool unpack_pictures(std::string_view value, std::vector<Picture>& out, std::string& why);

// `pictures` written into the recording `file`, in place of those it had (none: taken out);
// everything else stays, byte for byte. A recording cut short is closed first, its description as
// `metadata::write_own` leaves it. False with a line when it is no `.ged` or a picture breaks a
// limit; `file` is then as it was.
bool put_pictures(std::vector<uint8_t>& file, std::span<const Picture> pictures,
                  std::string& error);

// The pictures of a recording: a file's (off its end), a whole recording's bytes (a series'
// entry: `SeriesEntry::bytes`), a final meta's. Empty: it has none that can be read.
std::vector<Picture> pictures_of_file(const std::filesystem::path& path);
std::vector<Picture> pictures_of(std::span<const uint8_t> file);
std::vector<Picture> pictures_of(const Meta& final_meta);

// The picture decoded: nothing, with a line, when it is damaged or not the size it says.
std::optional<lab::Picture> picture_pixels(const Picture& picture, std::string& error);

// What is left when a recording is trimmed to [from_ms, to_ms]: pictures outside gone, the others'
// times counted from the new start. `matches`: where each match of the old description now stands
// (-1: gone; metadata::cut_to).
void cut_pictures(std::vector<Picture>& pictures, int64_t from_ms, int64_t to_ms,
                  std::span<const int> matches);

// The pictures put into a final meta in place of those there (none: taken out), before its
// description.
void set_pictures(Meta& final_meta, std::span<const Picture> pictures);

}  // namespace ge::replay
